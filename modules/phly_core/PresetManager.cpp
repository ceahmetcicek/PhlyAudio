#include "PresetManager.h"

namespace phly::core
{
namespace
{
    const juce::Identifier presetTag ("PHLYPRESET");
    const juce::Identifier presetNameProperty ("presetName");
}

//==============================================================================
PresetManager::PresetManager (juce::String pluginNameToUse, Callbacks callbacksToUse,
                              std::vector<Factory> factoryPresetsToUse, juce::File userDirectoryToUse)
    : pluginName (std::move (pluginNameToUse)),
      callbacks (std::move (callbacksToUse)),
      factoryPresets (std::move (factoryPresetsToUse)),
      userDirectory (userDirectoryToUse != juce::File() ? userDirectoryToUse : defaultUserDirectory (pluginName))
{
}

juce::File PresetManager::defaultUserDirectory (const juce::String& pluginName)
{
    // Kullanıcı presetleri BELGELER altında yaşar: %APPDATA% gizli bir yoldur,
    // kullanıcı kendi presetini bulup arkadaşına gönderemiyordu.
    const auto documents = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                               .getChildFile ("PhlyAudio")
                               .getChildFile ("Presets")
                               .getChildFile (pluginName);

    // Eski konumdan (v1 öncesi) taşıma: ilk açılışta kopyalanır, silinmez.
    const auto legacy = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                            .getChildFile ("PhlyAudio")
                            .getChildFile ("Presets")
                            .getChildFile (pluginName);

    if (legacy.isDirectory() && ! documents.isDirectory())
    {
        documents.createDirectory();

        for (const auto& file : legacy.findChildFiles (juce::File::findFiles, false,
                                                       juce::String ("*") + fileExtension))
            file.copyFileTo (documents.getChildFile (file.getFileName()));
    }

    return documents;
}

//==============================================================================
std::vector<PresetManager::Entry> PresetManager::getEntries() const
{
    std::vector<Entry> entries;

    for (const auto& factory : factoryPresets)
        entries.push_back ({ factory.name, true, {}, factory.category });

    if (userDirectory.isDirectory())
    {
        auto files = userDirectory.findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
        files.sort();

        for (const auto& file : files)
            entries.push_back ({ file.getFileNameWithoutExtension(), false, file });
    }

    return entries;
}

juce::String PresetManager::snapshotOf (const juce::ValueTree& tree) const
{
    return tree.isValid() ? tree.toXmlString (juce::XmlElement::TextFormat().singleLine()) : juce::String();
}

void PresetManager::applyLoaded (const juce::ValueTree& stateTree, const juce::String& name)
{
    if (callbacks.restore)
        callbacks.restore (stateTree);

    if (callbacks.setName)
        callbacks.setName (name);

    // Anlık görüntü, uygulamadan SONRA yakalanan durumdur (geri yükleme
    // sırasında yapılan doğrulama/kırpma "değişti" sayılmasın).
    loadedSnapshot = callbacks.capture ? snapshotOf (callbacks.capture()) : juce::String();
}

bool PresetManager::load (const Entry& entry)
{
    if (entry.isFactory)
    {
        for (const auto& factory : factoryPresets)
        {
            if (factory.name == entry.name && factory.build)
            {
                applyLoaded (factory.build(), factory.name);
                return true;
            }
        }

        return false;
    }

    return loadFile (entry.file);
}

bool PresetManager::loadByName (const juce::String& name)
{
    for (const auto& entry : getEntries())
        if (entry.name == name)
            return load (entry);

    return false;
}

bool PresetManager::loadFile (const juce::File& file)
{
    const auto xml = juce::parseXML (file);

    if (xml == nullptr || ! xml->hasTagName (presetTag.toString())
        || xml->getStringAttribute ("plugin") != pluginName)
        return false; // başka plugin'in ya da bozuk dosya

    const auto* stateXml = xml->getFirstChildElement();

    if (stateXml == nullptr)
        return false;

    applyLoaded (juce::ValueTree::fromXml (*stateXml), file.getFileNameWithoutExtension());
    return true;
}

bool PresetManager::save (const juce::String& name)
{
    const auto legalName = juce::File::createLegalFileName (name.trim());

    if (legalName.isEmpty() || ! callbacks.capture)
        return false;

    if (! userDirectory.createDirectory())
        return false;

    const auto state = callbacks.capture();

    juce::XmlElement root (presetTag.toString());
    root.setAttribute ("plugin", pluginName);
    root.setAttribute ("version", 1);
    root.setAttribute ("name", legalName);

    if (auto stateXml = state.createXml())
        root.addChildElement (stateXml.release());

    const auto file = userDirectory.getChildFile (legalName + fileExtension);

    if (! root.writeTo (file))
        return false;

    if (callbacks.setName)
        callbacks.setName (legalName);

    loadedSnapshot = snapshotOf (state);
    return true;
}

bool PresetManager::remove (const juce::String& name)
{
    const auto file = userDirectory.getChildFile (juce::File::createLegalFileName (name) + fileExtension);

    if (! file.existsAsFile() || ! file.deleteFile())
        return false;

    if (getCurrentName() == name && callbacks.setName)
    {
        callbacks.setName ({});
        loadedSnapshot.clear();
    }

    return true;
}

//==============================================================================
int PresetManager::indexOfCurrent (const std::vector<Entry>& entries) const
{
    const auto current = getCurrentName();

    for (int i = 0; i < (int) entries.size(); ++i)
        if (entries[(size_t) i].name == current)
            return i;

    return -1;
}

bool PresetManager::next()
{
    const auto entries = getEntries();

    if (entries.empty())
        return false;

    const int index = indexOfCurrent (entries);
    return load (entries[(size_t) ((index + 1) % (int) entries.size())]);
}

bool PresetManager::previous()
{
    const auto entries = getEntries();

    if (entries.empty())
        return false;

    const int index = indexOfCurrent (entries);
    const int count = (int) entries.size();
    return load (entries[(size_t) (index <= 0 ? count - 1 : index - 1)]);
}

juce::String PresetManager::getCurrentName() const
{
    return callbacks.getName ? callbacks.getName() : juce::String();
}

bool PresetManager::isCurrentUserPreset() const
{
    const auto current = getCurrentName();

    if (current.isEmpty())
        return false;

    for (const auto& factory : factoryPresets)
        if (factory.name == current)
            return false;

    return userDirectory.getChildFile (current + fileExtension).existsAsFile();
}

bool PresetManager::isModified()
{
    if (getCurrentName().isEmpty() || ! callbacks.capture)
        return false;

    const auto now = snapshotOf (callbacks.capture());

    // Proje yeniden açıldığında anlık görüntü yok: kayıtlı durum, presetin
    // kaydedildiği andaki hâli kabul edilir.
    if (loadedSnapshot.isEmpty())
        loadedSnapshot = now;

    return now != loadedSnapshot;
}

//==============================================================================
juce::ValueTree PresetManager::buildApvtsState (juce::AudioProcessorValueTreeState& state,
                                                const std::map<juce::String, float>& values)
{
    auto tree = state.copyState();
    tree.removeProperty (presetNameProperty, nullptr);

    for (auto child : tree)
    {
        if (! child.hasType ("PARAM"))
            continue;

        const auto id = child["id"].toString();
        auto* parameter = state.getParameter (id);

        if (parameter == nullptr)
            continue;

        const auto it = values.find (id);
        const auto value = it != values.end() ? it->second
                                              : parameter->convertFrom0to1 (parameter->getDefaultValue());

        child.setProperty ("value", (double) value, nullptr);
    }

    return tree;
}

PresetManager::Callbacks PresetManager::apvtsCallbacks (juce::AudioProcessorValueTreeState& state)
{
    Callbacks result;

    result.capture = [&state]
    {
        auto tree = state.copyState();
        tree.removeProperty (presetNameProperty, nullptr); // ad durumun parçası değil
        return tree;
    };

    result.restore = [&state] (const juce::ValueTree& tree)
    {
        if (tree.hasType (state.state.getType()))
            state.replaceState (tree.createCopy());
    };

    result.getName = [&state] { return state.state[presetNameProperty].toString(); };

    result.setName = [&state] (const juce::String& name)
    {
        state.state.setProperty (presetNameProperty, name, nullptr);
    };

    return result;
}
} // namespace phly::core
