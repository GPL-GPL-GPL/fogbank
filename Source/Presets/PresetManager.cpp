#include "PresetManager.h"
#include "../Params.h"

namespace fog
{
juce::StringArray PresetManager::getNames() const
{
    juce::StringArray names;
    for (auto& p : factoryPresets())
        names.add (p.name);
    return names;
}

void PresetManager::resetAllToDefaults()
{
    for (auto* param : apvts.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());
}

void PresetManager::setPlain (const char* paramId, float plainValue)
{
    if (auto* param = apvts.getParameter (paramId))
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
    else
        jassertfalse;   // preset refers to an unknown parameter id
}

void PresetManager::applyPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size())
        return;
    resetAllToDefaults();
    for (auto& [paramId, value] : list[(size_t) index].values)
        setPlain (paramId, value);
    currentIndex = index;
}

void PresetManager::saveToFile (const juce::File& file) const
{
    if (auto xml = apvts.copyState().createXml())
        xml->writeTo (file);
}

bool PresetManager::loadFromFile (const juce::File& file)
{
    if (auto xml = juce::XmlDocument::parse (file))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            return true;
        }
    }
    return false;
}

} // namespace fog
