#include "HostParams.h"
#include "../Params.h"
#include "../Engines/Undertow/UndertowParams.h"

namespace host
{
juce::AudioProcessorValueTreeState::ParameterLayout createHostParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID (id::engine, 2), "Engine",
        juce::StringArray { "Fogbank", "Undertow" }, 0));

    fog::addParameters (layout);
    bass::addParameters (layout);
    return layout;
}

bool applyStateXml (juce::AudioProcessorValueTreeState& apvts,
                    const juce::XmlElement& xml,
                    const std::function<bool (const juce::String&)>& acceptParam)
{
    if (! xml.hasTagName (apvts.state.getType()))
        return false;

    const int schema = xml.getIntAttribute ("schemaVersion", 2);
    if (schema > currentSchemaVersion)
        return false;   // refuse to guess at future formats

    // Index incoming PARAM values by id.
    std::map<juce::String, float> incoming;
    for (auto* child : xml.getChildWithTagNameIterator ("PARAM"))
        incoming[child->getStringAttribute ("id")] = (float) child->getDoubleAttribute ("value");

    for (auto* p : apvts.processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (ranged == nullptr)
            continue;
        const auto paramId = ranged->paramID;
        if (acceptParam != nullptr && ! acceptParam (paramId))
            continue;

        if (auto it = incoming.find (paramId); it != incoming.end())
            ranged->setValueNotifyingHost (ranged->convertTo0to1 (it->second));
        else
            ranged->setValueNotifyingHost (ranged->getDefaultValue());   // never keep stale values
    }

    // Pre-v3 states know nothing of engines: they are Fogbank states.
    if (schema < 3 && (acceptParam == nullptr))
        if (auto* eng = apvts.getParameter (id::engine))
            eng->setValueNotifyingHost (eng->getDefaultValue());

    apvts.state.setProperty ("schemaVersion", currentSchemaVersion, nullptr);
    return true;
}

void resetParamsToDefault (juce::AudioProcessorValueTreeState& apvts,
                           const std::function<bool (const juce::String&)>& match)
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (match (ranged->paramID))
                ranged->setValueNotifyingHost (ranged->getDefaultValue());
}

} // namespace host
