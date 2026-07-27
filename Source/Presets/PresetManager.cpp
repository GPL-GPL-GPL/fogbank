#include "PresetManager.h"
#include "../Params.h"
#include "../Host/HostParams.h"
#include "../Shared/LfoShaper/LfoEngine.h"

namespace fog
{
juce::StringArray PresetManager::getNamesForEngine (const juce::String& engineId) const
{
    juce::StringArray names;
    for (auto& p : factoryPresets())
        if (engineId == p.engineId)
            names.add (p.name);
    return names;
}

int PresetManager::getCurrentIndex (const juce::String& engineId) const
{
    auto it = currentIdx.find (engineId);
    return it != currentIdx.end() ? it->second : 0;
}

void PresetManager::resetEngineParams (const juce::String& engineId)
{
    const auto prefix = prefixFor (engineId);
    host::resetParamsToDefault (apvts, [&] (const juce::String& paramId)
                                        { return paramId.startsWith (prefix); });
}

void PresetManager::resetEngineShapes (const juce::String& engineId)
{
    if (lfoStore == nullptr)
        return;
    const auto prefix = prefixFor (engineId);
    for (int i = 0; i < lfo::LfoShapeStore::numSlots; ++i)
        if (juce::String (lfo::LfoShapeStore::slotNames[i]).startsWith (prefix))
            lfoStore->setShape (i, lfo::LfoShape::sine());
}

void PresetManager::applyPreset (const juce::String& engineId, int indexInEngineList)
{
    int seen = 0;
    for (auto& preset : factoryPresets())
    {
        if (engineId != preset.engineId)
            continue;
        if (seen++ != indexInEngineList)
            continue;

        resetEngineParams (engineId);
        resetEngineShapes (engineId);   // factory presets start from the sine shape
        for (auto& [paramId, value] : preset.values)
        {
            if (auto* param = apvts.getParameter (paramId))
                param->setValueNotifyingHost (param->convertTo0to1 (value));
            else
                jassertfalse;   // preset refers to an unknown parameter id
        }
        currentIdx[engineId] = indexInEngineList;
        return;
    }
}

void PresetManager::saveToFile (const juce::String& engineId, const juce::File& file) const
{
    juce::XmlElement xml ("FogPreset");
    xml.setAttribute ("engine", engineId);
    xml.setAttribute ("schemaVersion", host::currentSchemaVersion);

    const auto prefix = prefixFor (engineId);
    for (auto* p : apvts.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (ranged->paramID.startsWith (prefix))
            {
                auto* child = xml.createNewChildElement ("PARAM");
                child->setAttribute ("id", ranged->paramID);
                child->setAttribute ("value", ranged->convertFrom0to1 (ranged->getValue()));
            }

    if (lfoStore != nullptr)
        for (int i = 0; i < lfo::LfoShapeStore::numSlots; ++i)
            if (juce::String (lfo::LfoShapeStore::slotNames[i]).startsWith (prefix))
                if (auto shapeXml = lfoStore->getShape (i).toTree (lfo::LfoShapeStore::slotNames[i]).createXml())
                    xml.addChildElement (shapeXml.release());

    xml.writeTo (file);
}

bool PresetManager::loadFromFile (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr)
        return false;

    // Legacy full-state .fogbank: treat as a Fogbank-engine preset forever.
    if (xml->hasTagName (apvts.state.getType()))
    {
        const bool ok = host::applyStateXml (apvts, *xml,
            [] (const juce::String& paramId) { return paramId.startsWith ("fog_"); });
        if (ok)
        {
            // Adopt the file's Fogbank LFO shapes (audit fix 11): reset both
            // fog slots to the default first, then merge matching SHAPE
            // children. Pre-v3 files have no LFO_SHAPES and land on the sine
            // defaults; v3 full-state files keep their drawn shapes.
            resetEngineShapes ("fog");
            if (lfoStore != nullptr)
                if (auto* shapes = xml->getChildByName ("LFO_SHAPES"))
                    for (auto* shapeXml : shapes->getChildWithTagNameIterator ("SHAPE"))
                    {
                        const int slot = lfo::LfoShapeStore::slotIndex (shapeXml->getStringAttribute ("slot"));
                        if (slot >= 0 && juce::String (lfo::LfoShapeStore::slotNames[slot]).startsWith ("fog_"))
                            lfoStore->setShape (slot,
                                lfo::LfoShape::fromTree (juce::ValueTree::fromXml (*shapeXml)));
                    }
            if (auto* eng = apvts.getParameter (host::id::engine))
                eng->setValueNotifyingHost (0.0f);   // fog is engine 0
        }
        return ok;
    }

    if (! xml->hasTagName ("FogPreset"))
        return false;
    if (xml->getIntAttribute ("schemaVersion", 3) > host::currentSchemaVersion)
        return false;

    const auto engineId = xml->getStringAttribute ("engine", "fog");
    if (engineId != "fog" && engineId != "bass")
        return false;   // audit fix 15: reject unknown ids before any mutation
    const auto prefix = prefixFor (engineId);

    resetEngineParams (engineId);
    resetEngineShapes (engineId);
    if (lfoStore != nullptr)
        for (auto* shapeXml : xml->getChildWithTagNameIterator ("SHAPE"))
        {
            const int slot = lfo::LfoShapeStore::slotIndex (shapeXml->getStringAttribute ("slot"));
            if (slot >= 0 && juce::String (lfo::LfoShapeStore::slotNames[slot]).startsWith (prefix))
                lfoStore->setShape (slot, lfo::LfoShape::fromTree (juce::ValueTree::fromXml (*shapeXml)));
        }
    for (auto* child : xml->getChildWithTagNameIterator ("PARAM"))
    {
        const auto paramId = child->getStringAttribute ("id");
        if (! paramId.startsWith (prefix))
            continue;   // scoped files may only touch their own engine
        if (auto* param = apvts.getParameter (paramId))
            param->setValueNotifyingHost (param->convertTo0to1 ((float) child->getDoubleAttribute ("value")));
    }

    // Loading an engine's preset switches to that engine.
    if (auto* eng = apvts.getParameter (host::id::engine))
        eng->setValueNotifyingHost (eng->convertTo0to1 (engineId == "bass" ? 1.0f : 0.0f));
    return true;
}

} // namespace fog
