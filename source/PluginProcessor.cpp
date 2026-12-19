            dc += dcSpeed * (mid - dc);
            mid -= dc;

            // Orthogonal four-delay feedback network with high-frequency loss.
            const float a = room[0].read (dark), b = room[1].read (dark);
            const float c = room[2].read (dark), d = room[3].read (dark);
            const float sum = 0.5f * (a + b + c + d);
            room[0].write (mid + side, a - sum);
            room[1].write (mid - side, b - sum);
            room[2].write (-mid, c - sum);
            room[3].write (side, d - sum);
            mid += 0.31f * values[space] * (a + b - c + d);
            side += 0.38f * values[space] * (a - b + c + d);
            const float gain = values[volume] * 1.28f;
            side *= values[width];
            left[sample] = protect (gain * (right != nullptr ? mid - side : mid));
            if (right != nullptr)
                right[sample] = protect (gain * (mid + side));
        }
    }
};

PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "GrandPiano", makeLayout()),
      piano (std::make_unique<Piano> (parameters))
{
}

PluginProcessor::~PluginProcessor() = default;

const juce::String PluginProcessor::getName() const { return JucePlugin_Name; }
bool PluginProcessor::acceptsMidi() const { return true; }
bool PluginProcessor::producesMidi() const { return false; }
bool PluginProcessor::isMidiEffect() const { return false; }
double PluginProcessor::getTailLengthSeconds() const { return 29.0; }
int PluginProcessor::getNumPrograms() { return 1; }
int PluginProcessor::getCurrentProgram() { return 0; }
void PluginProcessor::setCurrentProgram (int) {}
const juce::String PluginProcessor::getProgramName (int) { return "Concert Grand"; }
void PluginProcessor::changeProgramName (int, const juce::String&) {}

void PluginProcessor::prepareToPlay (double sampleRate, int)
{
    piano->prepare (sampleRate > 0.0 ? sampleRate : 44100.0);
}

void PluginProcessor::releaseResources()
{
    reset();
    piano->rate = 0;
}

void PluginProcessor::reset()
{
    piano->clear();
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return layouts.inputBuses.isEmpty()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    if (piano->rate > 0 && buffer.getNumChannels() > 0)
    {
        piano->update();
        const int length = buffer.getNumSamples();
        auto* left = buffer.getWritePointer (0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
        int cursor = 0;
        for (const auto event : midi)
        {
            const int next = juce::jlimit (cursor, length, event.samplePosition);
            piano->render (left, right, cursor, next);
            piano->midi (event.data, event.numBytes);
            cursor = next;
        }
        piano->render (left, right, cursor, length);
    }
    midi.clear();
}

bool PluginProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor (*this);
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType().toString()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}
