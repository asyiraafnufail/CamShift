#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <signalsmith-stretch.h>
#include <algorithm>
#include <cmath>
#include <vector>

static_assert (sizeof (signalsmith::stretch::SignalsmithStretch<float>) > 0,
               "signalsmith-stretch header must compile cleanly.");

CamShiftAudioProcessor::AnalysisThread::AnalysisThread (CamShiftAudioProcessor& owner)
    : juce::Thread ("CamShiftAnalysis"), processor (owner)
{
}

void CamShiftAudioProcessor::AnalysisThread::run()
{
    while (! threadShouldExit())
    {
        JobRequest job;
        {
            const juce::ScopedLock lock (processor.stateLock);
            if (processor.pendingJob.type != JobType::None)
            {
                job = processor.pendingJob;
                processor.pendingJob.type = JobType::None;
                processor.cancelRequested.store (false, std::memory_order_release);
            }
        }

        if (job.type == JobType::None)
        {
            wait (200);
            continue;
        }

        if (job.type == JobType::LoadFile)
            processor.runLoadFileJob (job);
        else if (job.type == JobType::ReanalyzeTrim)
            processor.runReanalyzeJob (job);
    }
}

CamShiftAudioProcessor::CamShiftAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout()),
      analysisThread (*this)
{
    formatManager.registerBasicFormats();
    analysisThread.startThread (juce::Thread::Priority::normal);
}

CamShiftAudioProcessor::~CamShiftAudioProcessor()
{
    cancelRequested.store (true, std::memory_order_release);
    analysisThread.stopThread (2000);
}

juce::AudioProcessorValueTreeState::ParameterLayout CamShiftAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 },
        "Mode",
        juce::StringArray { "VOCAL", "INSTRUMENT" },
        0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "formantShift", 1 },
        "Formant Shift",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f),
        0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "fineTune", 1 },
        "Fine Tune",
        juce::NormalisableRange<float> (-50.0f, 50.0f, 1.0f),
        0.0f));

    params.push_back (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { "targetKey", 1 },
        "Target Key",
        0,
        23,
        7)); // Default 8A (A Min)

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "flipOctave", 1 },
        "Flip Octave",
        false));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "abShifted", 1 },
        "A/B Shifted",
        true));

    return { params.begin(), params.end() };
}

void CamShiftAudioProcessor::prepareToPlay (double sampleRate, int)
{
    hostSampleRate.store (sampleRate > 0.0 ? sampleRate : 48000.0, std::memory_order_release);
}

void CamShiftAudioProcessor::releaseResources()
{
}

bool CamShiftAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void CamShiftAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (int ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

void CamShiftAudioProcessor::loadAudioFile (const juce::File& file)
{
    if (! file.existsAsFile())
    {
        setError ("File not found. | File tidak ditemukan.");
        return;
    }

    {
        const juce::ScopedLock lock (stateLock);
        pendingJob.type = JobType::LoadFile;
        pendingJob.file = file;
        pendingJob.trimIn = 0.0f;
        pendingJob.trimOut = 1.0f;
        pendingJob.targetSampleRate = hostSampleRate.load (std::memory_order_acquire);
        errorMessage.clear();
    }

    cancelRequested.store (true, std::memory_order_release);
    status.store (Status::Analyzing, std::memory_order_release);
    sendChangeMessage();
    analysisThread.notify();
}

void CamShiftAudioProcessor::setTrimRange (float inNorm, float outNorm)
{
    const float clampedIn = std::clamp (inNorm, 0.0f, 0.98f);
    const float clampedOut = std::clamp (outNorm, clampedIn + 0.02f, 1.0f);

    bool hasAudio = false;
    {
        const juce::ScopedLock lock (stateLock);
        trimInNorm = clampedIn;
        trimOutNorm = clampedOut;
        hasAudio = (sourceBuffer != nullptr && sourceBuffer->getNumSamples() > 0);
        if (hasAudio)
        {
            pendingJob.type = JobType::ReanalyzeTrim;
            pendingJob.trimIn = clampedIn;
            pendingJob.trimOut = clampedOut;
        }
    }

    if (hasAudio)
    {
        cancelRequested.store (true, std::memory_order_release);
        status.store (Status::Analyzing, std::memory_order_release);
        sendChangeMessage();
        analysisThread.notify();
    }
}

void CamShiftAudioProcessor::setManualDetectedKey (int keyIndex)
{
    if (keyIndex < 0 || keyIndex >= 24)
        return;

    {
        const juce::ScopedLock lock (stateLock);
        activeDetectedKeyIndex = keyIndex;
        detectedKeyManual = true;
    }
    sendChangeMessage();
}

void CamShiftAudioProcessor::runLoadFileJob (const JobRequest& job)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (job.file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
    {
        setError ("Unsupported or corrupt audio file. | Format audio tidak didukung atau rusak.");
        return;
    }

    if (cancelRequested.load (std::memory_order_acquire) || analysisThread.threadShouldExit())
        return;

    const int64_t maxAllowedSamples = static_cast<int64_t> (reader->sampleRate * 600.0); // 10 min safety cap
    const int numInputSamples = static_cast<int> (std::min<int64_t> (reader->lengthInSamples, maxAllowedSamples));
    const int srcChannels = static_cast<int> (std::max<unsigned int> (1, reader->numChannels));

    juce::AudioBuffer<float> rawBuffer (2, numInputSamples);
    rawBuffer.clear();

    if (srcChannels == 1)
    {
        reader->read (&rawBuffer, 0, numInputSamples, 0, true, false);
        rawBuffer.copyFrom (1, 0, rawBuffer, 0, 0, numInputSamples);
    }
    else
    {
        reader->read (&rawBuffer, 0, numInputSamples, 0, true, true);
    }

    if (cancelRequested.load (std::memory_order_acquire) || analysisThread.threadShouldExit())
        return;

    const double srcSR = reader->sampleRate;
    const double dstSR = (job.targetSampleRate > 0.0) ? job.targetSampleRate : srcSR;
    auto normalized = std::make_shared<juce::AudioBuffer<float>>();

    if (std::abs (srcSR - dstSR) > 1.0)
    {
        const double ratio = srcSR / dstSR;
        const int numOutSamples = std::max (1, static_cast<int> (std::llround (static_cast<double> (numInputSamples) / ratio)));
        normalized->setSize (2, numOutSamples, false, false, true);

        juce::LagrangeInterpolator interpL;
        juce::LagrangeInterpolator interpR;
        interpL.process (ratio, rawBuffer.getReadPointer (0), normalized->getWritePointer (0), numOutSamples);
        interpR.process (ratio, rawBuffer.getReadPointer (1), normalized->getWritePointer (1), numOutSamples);
    }
    else
    {
        normalized->makeCopyOf (rawBuffer, true);
    }

    if (cancelRequested.load (std::memory_order_acquire) || analysisThread.threadShouldExit())
        return;

    const auto detection = CamShift::KeyDetector::analyze (*normalized,
                                                           dstSR,
                                                           0,
                                                           normalized->getNumSamples(),
                                                           &cancelRequested);

    if (cancelRequested.load (std::memory_order_acquire) || analysisThread.threadShouldExit())
        return;

    {
        const juce::ScopedLock lock (stateLock);
        sourceBuffer = normalized;
        sourceFileName = job.file.getFileName();
        originalSampleRate = srcSR;
        loadedSampleRate = dstSR;
        durationSeconds = static_cast<double> (normalized->getNumSamples()) / dstSR;
        trimInNorm = 0.0f;
        trimOutNorm = 1.0f;
        keyResult = detection;
        detectedKeyManual = false;
        activeDetectedKeyIndex = detection.valid ? detection.top3[0].keyIndex : -1;
        errorMessage.clear();
    }

    status.store (Status::Ready, std::memory_order_release);
    sendChangeMessage();
}

void CamShiftAudioProcessor::runReanalyzeJob (const JobRequest& job)
{
    std::shared_ptr<const juce::AudioBuffer<float>> buf;
    double sr = 48000.0;
    {
        const juce::ScopedLock lock (stateLock);
        buf = sourceBuffer;
        sr = loadedSampleRate;
    }

    if (buf == nullptr || buf->getNumSamples() <= 0)
        return;

    const int total = buf->getNumSamples();
    const int startSample = std::clamp (static_cast<int> (std::round (job.trimIn * static_cast<float> (total))), 0, total - 1);
    const int endSample = std::clamp (static_cast<int> (std::round (job.trimOut * static_cast<float> (total))), startSample + 1, total);

    const auto detection = CamShift::KeyDetector::analyze (*buf, sr, startSample, endSample - startSample, &cancelRequested);
    if (cancelRequested.load (std::memory_order_acquire) || analysisThread.threadShouldExit())
        return;

    {
        const juce::ScopedLock lock (stateLock);
        keyResult = detection;
        if (! detectedKeyManual)
            activeDetectedKeyIndex = detection.valid ? detection.top3[0].keyIndex : -1;
    }

    status.store (Status::Ready, std::memory_order_release);
    sendChangeMessage();
}

void CamShiftAudioProcessor::setError (const juce::String& message)
{
    {
        const juce::ScopedLock lock (stateLock);
        errorMessage = message;
    }
    status.store (Status::Error, std::memory_order_release);
    sendChangeMessage();
}

std::shared_ptr<const juce::AudioBuffer<float>> CamShiftAudioProcessor::getSourceBuffer() const
{
    const juce::ScopedLock lock (stateLock);
    return sourceBuffer;
}

CamShift::KeyDetectionResult CamShiftAudioProcessor::getKeyDetectionResult() const
{
    const juce::ScopedLock lock (stateLock);
    return keyResult;
}

int CamShiftAudioProcessor::getActiveDetectedKeyIndex() const
{
    const juce::ScopedLock lock (stateLock);
    return activeDetectedKeyIndex;
}

bool CamShiftAudioProcessor::isDetectedKeyManual() const
{
    const juce::ScopedLock lock (stateLock);
    return detectedKeyManual;
}

juce::String CamShiftAudioProcessor::getSourceFileName() const
{
    const juce::ScopedLock lock (stateLock);
    return sourceFileName;
}

double CamShiftAudioProcessor::getDurationSeconds() const
{
    const juce::ScopedLock lock (stateLock);
    return durationSeconds;
}

double CamShiftAudioProcessor::getOriginalSampleRate() const
{
    const juce::ScopedLock lock (stateLock);
    return originalSampleRate;
}

float CamShiftAudioProcessor::getTrimInNorm() const
{
    const juce::ScopedLock lock (stateLock);
    return trimInNorm;
}

float CamShiftAudioProcessor::getTrimOutNorm() const
{
    const juce::ScopedLock lock (stateLock);
    return trimOutNorm;
}

juce::String CamShiftAudioProcessor::getErrorMessage() const
{
    const juce::ScopedLock lock (stateLock);
    return errorMessage;
}

int CamShiftAudioProcessor::getActiveSemitoneShift() const
{
    const int det = getActiveDetectedKeyIndex();
    const auto* rawTarget = apvts.getRawParameterValue ("targetKey");
    const auto* rawFlip = apvts.getRawParameterValue ("flipOctave");
    const int tgt = (rawTarget != nullptr) ? static_cast<int> (std::round (rawTarget->load())) : 7;
    const bool flip = (rawFlip != nullptr) && (rawFlip->load() > 0.5f);
    return CamShift::computeActiveSemitones (det, tgt, flip);
}

float CamShiftAudioProcessor::getTotalCentsShift() const
{
    const int st = getActiveSemitoneShift();
    const auto* rawFine = apvts.getRawParameterValue ("fineTune");
    const float fine = (rawFine != nullptr) ? rawFine->load() : 0.0f;
    return CamShift::computeTotalCents (st, fine);
}

juce::AudioProcessorEditor* CamShiftAudioProcessor::createEditor()
{
    return new CamShiftAudioProcessorEditor (*this);
}

void CamShiftAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void CamShiftAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CamShiftAudioProcessor();
}
