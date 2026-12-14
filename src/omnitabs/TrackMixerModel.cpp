#include "omnitabs/TrackMixerModel.h"

#include <algorithm>
#include <cmath>

namespace omnitube::omnitabs
{
namespace
{
juce::String sanitizeKey(const juce::String& raw)
{
    juce::String out;
    for (int i = 0; i < raw.length() && out.length() < 40; ++i)
    {
        const auto c = raw[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_')
            out += c;
        else if (c == ' ')
            out += '_';
    }
    return out.isEmpty() ? "track" : out.toLowerCase();
}

juce::File getMixFile(const AppPaths& paths, const juce::String& songId)
{
    return paths.getOmniTabsDir().getChildFile("mixes").getChildFile(sanitizeKey(songId) + ".mix.json");
}
} // namespace

juce::String TrackMixerModel::makeStableTrackId(int index, const juce::String& name)
{
    return "t" + juce::String(index) + "_" + sanitizeKey(name);
}

juce::String TrackMixerModel::gmProgramLabel(int program, bool isPercussion)
{
    if (isPercussion)
        return "Drums (Ch 10)";
    if (program >= 24 && program <= 25) return "Acoustic Guitar";
    if (program >= 26 && program <= 28) return "Clean Guitar";
    if (program == 29) return "Overdrive Guitar";
    if (program == 30) return "Distortion Guitar";
    if (program == 31) return "Guitar Harmonics";
    if (program >= 32 && program <= 39) return "Bass";
    if (program >= 0 && program <= 7)   return "Piano";
    if (program >= 16 && program <= 23) return "Organ";
    if (program >= 40 && program <= 51) return "Strings";
    if (program >= 80 && program <= 95) return "Synth";
    return "GM " + juce::String(std::clamp(program, 0, 127));
}

void TrackMixerModel::setTracks(const std::vector<TrackMixState>& newTracks)
{
    tracks = newTracks;
    prePlayActive = false;
    prePlayTargetIndex = -1;
    prePlaySnapshot.clear();
    lastLoadHadRevisionMismatch = false;
    for (size_t i = 0; i < tracks.size(); ++i)
    {
        tracks[i].trackIndex = static_cast<int>(i);
        if (tracks[i].stableTrackId.isEmpty())
            tracks[i].stableTrackId = makeStableTrackId(static_cast<int>(i), tracks[i].name);
        if (tracks[i].instrumentName.isEmpty())
            tracks[i].instrumentName = gmProgramLabel(tracks[i].gmProgram, tracks[i].isPercussion);
        tracks[i].volume = std::clamp(std::isfinite(tracks[i].volume) ? tracks[i].volume : 1.0, kMinVolume, kMaxVolume);
    }
}

void TrackMixerModel::setMasterSynthVolume(double vol) noexcept
{
    if (!std::isfinite(vol))
        return;
    masterSynthVolume = std::clamp(vol, 0.0, 1.5);
}

void TrackMixerModel::setTrackMute(int trackIndex, bool muted)
{
    if (trackIndex >= 0 && trackIndex < static_cast<int>(tracks.size()))
        tracks[static_cast<size_t>(trackIndex)].muted = muted;
}

void TrackMixerModel::setTrackSolo(int trackIndex, bool solo)
{
    if (trackIndex >= 0 && trackIndex < static_cast<int>(tracks.size()))
        tracks[static_cast<size_t>(trackIndex)].solo = solo;
}

void TrackMixerModel::setTrackVolume(int trackIndex, double volume)
{
    if (trackIndex >= 0 && trackIndex < static_cast<int>(tracks.size()) && std::isfinite(volume))
        tracks[static_cast<size_t>(trackIndex)].volume = std::clamp(volume, kMinVolume, kMaxVolume);
}

void TrackMixerModel::setTrackProgramOverride(int trackIndex, int gmProgramOrMinusOne)
{
    if (trackIndex >= 0 && trackIndex < static_cast<int>(tracks.size()))
    {
        tracks[static_cast<size_t>(trackIndex)].programOverride =
            (gmProgramOrMinusOne < 0) ? -1 : std::clamp(gmProgramOrMinusOne, 0, 127);
    }
}

bool TrackMixerModel::isAnySolo() const noexcept
{
    for (const auto& t : tracks)
        if (t.solo)
            return true;
    return false;
}

bool TrackMixerModel::isTrackEffectivelyAudible(int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= static_cast<int>(tracks.size()))
        return false;
    const auto& t = tracks[static_cast<size_t>(trackIndex)];
    if (t.muted)
        return false;
    if (isAnySolo() && !t.solo)
        return false;
    return t.volume > 1e-4;
}

bool TrackMixerModel::isLikelyLeadGuitar(const TrackMixState& t)
{
    if (t.isPercussion)
        return false;
    const auto lower = t.name.toLowerCase();
    if (lower.contains("bass") || lower.contains("bajo") || lower.contains("drum") || lower.contains("bater"))
        return false;
    if (lower.contains("lead") || lower.contains("solo") || lower.contains("melod"))
        return true;
    const bool isGuitarProg = (t.gmProgram >= 24 && t.gmProgram <= 31);
    if (isGuitarProg && !lower.contains("rhythm") && !lower.contains("ritm"))
        return true;
    return false;
}

bool TrackMixerModel::isLikelyAccompaniment(const TrackMixState& t)
{
    if (t.isPercussion)
        return true;
    const auto lower = t.name.toLowerCase();
    if (lower.contains("bass") || lower.contains("bajo") || lower.contains("drum") || lower.contains("bater")
        || lower.contains("rhythm") || lower.contains("ritm") || lower.contains("piano") || lower.contains("key"))
        return true;
    if ((t.gmProgram >= 32 && t.gmProgram <= 39) || (t.gmProgram >= 0 && t.gmProgram <= 7))
        return true;
    return false;
}

MixPresetActionResult TrackMixerModel::restoreAll()
{
    prePlayActive = false;
    prePlayTargetIndex = -1;
    prePlaySnapshot.clear();
    for (auto& t : tracks)
    {
        t.muted = false;
        t.solo = false;
        t.volume = 1.0;
    }
    return { true, static_cast<int>(tracks.size()), juce::String::fromUTF8("Mezcla restaurada (todas las pistas activas al 100%).") };
}

MixPresetActionResult TrackMixerModel::playThisTrack(int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= static_cast<int>(tracks.size()))
    {
        return { false, 0, juce::String::fromUTF8("Selecciona una pista válida para usar «Tocar esta pista».") };
    }

    if (!prePlayActive)
    {
        prePlaySnapshot.clear();
        prePlaySnapshot.reserve(tracks.size());
        for (const auto& t : tracks)
            prePlaySnapshot.push_back({ t.stableTrackId, t.muted, t.solo });
    }

    for (size_t i = 0; i < tracks.size(); ++i)
    {
        tracks[i].solo = false;
        tracks[i].muted = (static_cast<int>(i) == trackIndex);
    }

    prePlayActive = true;
    prePlayTargetIndex = trackIndex;
    return { true, 1,
             juce::String::fromUTF8("Tocar esta pista activo: silenciada «")
             + tracks[static_cast<size_t>(trackIndex)].name
             + juce::String::fromUTF8("» (acompañamiento audible; tu guitarra sigue por AmpliTube).") };
}

MixPresetActionResult TrackMixerModel::restorePrePlayMix()
{
    if (!prePlayActive || prePlaySnapshot.empty())
        return restoreAll();

    int restored = 0;
    for (size_t i = 0; i < tracks.size(); ++i)
    {
        for (const auto& prev : prePlaySnapshot)
        {
            if (prev.stableTrackId == tracks[i].stableTrackId)
            {
                tracks[i].muted = prev.muted;
                tracks[i].solo = prev.solo;
                ++restored;
                break;
            }
        }
    }

    prePlayActive = false;
    prePlayTargetIndex = -1;
    prePlaySnapshot.clear();
    return { true, restored, juce::String::fromUTF8("Mezcla previa restaurada.") };
}

MixPresetActionResult TrackMixerModel::muteAll()
{
    for (auto& t : tracks)
        t.muted = true;
    return { true, static_cast<int>(tracks.size()), juce::String::fromUTF8("Todas las pistas silenciadas.") };
}

MixPresetActionResult TrackMixerModel::muteLeadGuitars()
{
    int count = 0;
    for (auto& t : tracks)
    {
        if (isLikelyLeadGuitar(t))
        {
            t.muted = true;
            t.solo = false;
            ++count;
        }
    }
    if (count == 0)
    {
        return { false, 0,
                 juce::String::fromUTF8("No se identificó ninguna guitarra principal inequívoca; usa M en la pista deseada.") };
    }
    return { true, count,
             juce::String::fromUTF8("Silenciada(s) ") + juce::String(count) + juce::String::fromUTF8(" pista(s) de guitarra principal.") };
}

MixPresetActionResult TrackMixerModel::soloAccompaniment()
{
    int count = 0;
    for (auto& t : tracks)
    {
        if (isLikelyAccompaniment(t))
        {
            t.solo = true;
            t.muted = false;
            ++count;
        }
        else
        {
            t.solo = false;
        }
    }
    if (count == 0)
    {
        return { false, 0,
                 juce::String::fromUTF8("No se identificaron pistas de acompañamiento claras (bajo/batería/rítmica).") };
    }
    return { true, count,
             juce::String::fromUTF8("Solo acompañamiento activo (") + juce::String(count) + juce::String::fromUTF8(" pista(s)).") };
}

juce::var TrackMixerModel::toVar() const
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", kSchemaVersion);
    root->setProperty("masterSynthVolume", masterSynthVolume);
    if (scoreRevisionHash.isNotEmpty())
        root->setProperty("scoreRevisionHash", scoreRevisionHash);

    juce::Array<juce::var> arr;
    for (const auto& t : tracks)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty("stableTrackId", t.stableTrackId);
        o->setProperty("trackIndex", t.trackIndex);
        o->setProperty("name", t.name);
        o->setProperty("muted", t.muted);
        o->setProperty("solo", t.solo);
        o->setProperty("volume", t.volume);
        o->setProperty("programOverride", t.programOverride);
        arr.add(juce::var(o.release()));
    }
    root->setProperty("tracks", arr);
    return juce::var(root.release());
}

juce::String TrackMixerModel::toAlphaTabBridgeJson() const
{
    return juce::JSON::toString(toVar(), true);
}

bool TrackMixerModel::applySavedMixVar(const juce::var& savedVar)
{
    lastLoadHadRevisionMismatch = false;
    auto* root = savedVar.getDynamicObject();
    if (root == nullptr)
        return false;

    const auto savedRev = root->getProperty("scoreRevisionHash").toString().trim();
    if (savedRev.isNotEmpty() && scoreRevisionHash.isNotEmpty() && !savedRev.equalsIgnoreCase(scoreRevisionHash))
        lastLoadHadRevisionMismatch = true;

    if (root->hasProperty("masterSynthVolume"))
        setMasterSynthVolume(static_cast<double>(root->getProperty("masterSynthVolume")));

    auto* arr = root->getProperty("tracks").getArray();
    if (arr == nullptr)
        return false;

    int applied = 0;
    for (const auto& item : *arr)
    {
        auto* o = item.getDynamicObject();
        if (o == nullptr) continue;

        const auto savedId = o->getProperty("stableTrackId").toString();
        const int savedIdx = static_cast<int>(o->getProperty("trackIndex"));

        TrackMixState* target = nullptr;
        for (auto& t : tracks)
        {
            if (savedId.isNotEmpty() && t.stableTrackId == savedId)
            {
                target = &t;
                break;
            }
        }
        if (target == nullptr && savedIdx >= 0 && savedIdx < static_cast<int>(tracks.size()))
            target = &tracks[static_cast<size_t>(savedIdx)];

        if (target != nullptr)
        {
            target->muted = static_cast<bool>(o->getProperty("muted"));
            target->solo = static_cast<bool>(o->getProperty("solo"));
            if (o->hasProperty("volume"))
                target->volume = std::clamp(static_cast<double>(o->getProperty("volume")), kMinVolume, kMaxVolume);
            if (o->hasProperty("programOverride"))
                target->programOverride = static_cast<int>(o->getProperty("programOverride"));
            ++applied;
        }
    }
    return applied > 0;
}

bool TrackMixerModel::saveForSong(const AppPaths& paths, const juce::String& songId, const TrackMixerModel& model)
{
    if (songId.isEmpty() || !paths.ensureUserDirectoriesExist())
        return false;

    const auto target = getMixFile(paths, songId);
    const auto parent = target.getParentDirectory();
    if (!parent.isDirectory() && !parent.createDirectory())
        return false;

    const auto tmp = parent.getChildFile(target.getFileName() + ".tmp");
    if (!tmp.replaceWithText(juce::JSON::toString(model.toVar(), false)))
        return false;
    if (!tmp.moveFileTo(target))
    {
        tmp.deleteFile();
        return false;
    }
    return true;
}

bool TrackMixerModel::loadAndApplyForSong(const AppPaths& paths,
                                          const juce::String& songId,
                                          TrackMixerModel& model,
                                          const juce::String& expectedRevisionHash)
{
    if (expectedRevisionHash.isNotEmpty())
        model.setScoreRevisionHash(expectedRevisionHash);
    if (songId.isEmpty())
        return false;
    const auto f = getMixFile(paths, songId);
    if (!f.existsAsFile())
        return false;
    juce::var parsed;
    if (juce::JSON::parse(f.loadFileAsString(), parsed).failed())
        return false;
    return model.applySavedMixVar(parsed);
}

} // namespace omnitube::omnitabs
