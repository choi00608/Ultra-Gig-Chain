#include "PresetFiles.h"
#include <set>
#include <string_view>

using namespace ugc;
using juce::Result;
using juce::String;
using juce::ValueTree;
namespace
{
constexpr size_t MiB = 1024 * 1024;
constexpr const char *commonKeys[] = {"input", "output", "mix", "enabled", "polarity"};
const auto damaged = "The file is incomplete or damaged. Choose another copy.";
const auto changed = "The target has changed. Select the pedal again.";
bool number(const juce::var &v)
{
    return (v.isInt() || v.isInt64() || v.isDouble()) && std::isfinite((double)v);
}
bool integer(const juce::var &v, int lo, int hi)
{
    return number(v) && (double)v >= lo && (double)v <= hi && (double)v == std::floor((double)v);
}

// ValueTree accepts partial trees at EOF. Check the framing of the scalar-only UGC
// format first, including counts, property sizes and the final child count.
struct Frame
{
    const unsigned char *pos, *end;
    bool string()
    {
        auto *zero = static_cast<const unsigned char *>(std::memchr(pos, 0, std::min<size_t>(end - pos, 256)));
        if (zero == nullptr || zero == pos ||
            !juce::CharPointer_UTF8::isValidString(reinterpret_cast<const char *>(pos), (int)(zero - pos)))
            return false;
        pos = zero + 1;
        return true;
    }
    int count()
    {
        if (pos == end)
            return -1;
        const int n = *pos++;
        if (n > 4 || end - pos < n)
            return -1;
        unsigned value = 0;
        for (int i = 0; i < n; ++i)
            value |= unsigned(*pos++) << (8 * i);
        return value > 128 * MiB ? -1 : (int)value;
    }
    bool node(int depth)
    {
        if (depth > 2 || !string())
            return false;
        const int properties = count();
        if (properties < 0 || properties > 256)
            return false;
        std::array<std::string_view, 256> keys;
        for (int i = 0; i < properties; ++i)
        {
            auto *start = pos;
            if (!string())
                return false;
            auto key = std::string_view(reinterpret_cast<const char *>(start), (size_t)(pos - start - 1));
            if (std::find(keys.begin(), keys.begin() + i, key) != keys.begin() + i)
                return false;
            keys[i] = key;
            const int n = count();
            if (n < 1 || n > end - pos)
                return false;
            // JUCE var markers for int, bool, double, UTF-8 string and int64.
            switch (*pos)
            {
                case 1: if (n != 5) return false; break;
                case 2: case 3: if (n != 1) return false; break;
                case 4: case 6: if (n != 9) return false; break;
                case 5:
                    if (n < 2 || pos[n - 1] != 0 || std::memchr(pos + 1, 0, n - 2) ||
                        (n > 4096 && key != "wav0" && key != "wav1" && key != "model") ||
                        !juce::CharPointer_UTF8::isValidString(reinterpret_cast<const char *>(pos + 1), n - 2))
                        return false;
                    break;
                default: return false;
            }
            pos += n;
        }
        const int children = count();
        if (children < 0 || children > (depth == 0 ? 32768 : slots))
            return false;
        for (int i = 0; i < children; ++i)
            if (!node(depth + 1))
                return false;
        return true;
    }
};
Result checkValue(UGCProcessor &p, const String &key, const juce::var &v)
{
    auto *parameter = p.state.getParameter(key);
    if (!parameter)
        return Result::fail("Unsupported control. Check the plug-in version.");
    const auto &range = parameter->getNormalisableRange();
    const double x = number(v) ? (double)v : 0;
    if (!number(v) || x < range.start - .00001 || x > range.end + .00001 ||
        (range.interval > 0 && std::abs(x - range.snapToLegalValue((float)x)) > .0001))
        return Result::fail("Invalid value for " + parameter->getName(80) + ". Choose an intact preset.");
    return Result::ok();
}
Result validateModule(UGCProcessor &p, int slot, Kind k, const ValueTree &tree)
{
    bool hasControl = false;
    int common = 0;
    for (auto key : commonKeys)
    {
        const auto prop = "common_" + String(key);
        if (tree.hasProperty(prop))
        {
            ++common;
            if (auto r = checkValue(p, commonId(slot, key), tree[prop]); !r)
                return r;
        }
    }
    // Sparse early exports had no common controls. A complete export always has all five.
    if (common != 0 && common != 5)
        return Result::fail("Incomplete pedal settings. Common controls are missing.");
    for (const auto &sp : specs(k))
    {
        if (tree.hasProperty(sp.key))
        {
            hasControl = true;
            if (auto r = checkValue(p, id(slot, k, sp.key), tree[sp.key]); !r)
                return r;
        }
        else if (common && (sp.version == 1 || k == Kind::reverbPlus))
            return Result::fail("Incomplete pedal settings. Missing " + sp.name + ".");
    }
    return (hasControl || (k == Kind::nam && common == 5)) ? Result::ok() : Result::fail("No pedal controls found. Choose an intact preset.");
}
Result validateRig(UGCProcessor &p, ValueTree &tree)
{
    std::set<String> ids;
    for (auto node : tree)
    {
        if (!node.hasType("PARAM") || node.getNumChildren() || !node["id"].isString() || !node.hasProperty("value"))
            return Result::fail(damaged);
        const auto key = node["id"].toString();
        if (!ids.insert(key).second)
            return Result::fail("Duplicate control in rig. Choose an intact rig.");
        if (auto r = checkValue(p, key, node["value"]); !r)
            return r;
    }
    const auto addMissing = [&](const String &key, float def)
    {
        if (ids.count(key))
            return;
        ValueTree child("PARAM");
        child.setProperty("id", key, nullptr);
        child.setProperty("value", def, nullptr);
        tree.appendChild(child, nullptr);
    };
    for (auto key : {"input", "output", "mute", "reference", "bpm"})
        if (!ids.count(key))
            return Result::fail("Rig is missing the global " + String(key) + " control.");
    for (int slot = 0; slot < slots; ++slot)
    {
        for (auto key : commonKeys)
            if (!ids.count(commonId(slot, key)))
                return Result::fail("Rig is missing " + commonId(slot, key) + ".");
        for (int ki = 1; ki < (int)Kind::count; ++ki)
        {
            const auto kind = (Kind)ki;
            for (const auto &spec : specs(kind))
            {
                const auto key = id(slot, kind, spec.key);
                if (spec.version > 1)
                    addMissing(key, restoredDefault(kind, spec));
                else if (!ids.count(key))
                    return Result::fail("Rig is missing " + key + ".");
            }
        }
    }
    addMissing("quality", 1);
    addMissing("smoothing", 20);
    for (const auto &spec : globalExtras())
        addMissing(spec.key, spec.def);
    return Result::ok();
}
} // namespace

Result UGCProcessor::decodeAssets(const ValueTree &node, std::array<Asset, 2> &decoded, size_t &total)
{
    const bool nam = (int)node["kind"] == (int)Kind::nam;
    if (nam && (node.hasProperty("wav0") || node.hasProperty("wav1") || node.hasProperty("file1")))
        return Result::fail("Unexpected WAV in a NAM slot.");
    if (!nam && node.hasProperty("model"))
        return Result::fail("Unexpected NAM data in another effect.");
    for (int w = 0; w < (nam ? 1 : 2); ++w)
    {
        const auto label = nam ? String("NAM") : String(w == 0 ? "IR A" : "IR B");
        const auto bad = nam ? Result::fail("Damaged NAM data.") : Result::fail(label + " contains damaged WAV data. Choose another copy.");
        const auto tooLarge = nam ? Result::fail("NAM exceeds 8 MiB.") : Result::fail(label + " exceeds 32 MiB. Use a smaller WAV.");
        const auto key = nam ? String("model") : "wav" + String(w), fileKey = "file" + String(w);
        if ((node.hasProperty(key) && !node[key].isString()) ||
            (node.hasProperty(fileKey) && !node[fileKey].isString()))
            return bad;
        const auto encoded = node[key].toString();
        auto &a = decoded[w];
        a.filename = node[fileKey].toString();
        if (encoded.isEmpty() || encoded == "0.")
        {
            if (a.filename.isNotEmpty())
                return Result::fail(label + " is missing its embedded file. Restore an intact preset.");
            continue;
        }
        if (encoded.getNumBytesAsUTF8() > (nam ? 12 : 48) * MiB)
            return tooLarge;
        const int dot = encoded.indexOfChar('.');
        if (dot < 1 || dot > 8)
            return bad;
        const auto length = encoded.substring(0, dot);
        if (!length.containsOnly("0123456789"))
            return bad;
        const auto bytes = (size_t)length.getIntValue();
        if (bytes > (nam ? 8 : 32) * MiB)
            return tooLarge;
        if (total + bytes > 64 * MiB)
            return Result::fail("Embedded files exceed 64 MiB per rig. Clear unused IRs or models or use smaller files.");
        if (!bytes || a.filename.isEmpty() || encoded.getNumBytesAsUTF8() - dot - 1 != (bytes * 8 + 5) / 6)
            return bad;
        const auto *src = encoded.toRawUTF8() + dot + 1;
        for (; *src; ++src)
            if (!((*src >= 'A' && *src <= 'Z') || (*src >= 'a' && *src <= 'z') ||
                  (*src >= '0' && *src <= '9') || *src == '.' || *src == '+'))
                return bad;
        if (!a.bytes.fromBase64Encoding(encoded) || a.bytes.getSize() != bytes)
            return bad;
        total += bytes;
        if (nam)
        {
            std::string error;
            a.model = NamFile::parse(a.bytes.getData(), bytes, error);
            if (!a.model)
                return Result::fail(juce::String(error));
            continue;
        }
        juce::WavAudioFormat format;
        std::unique_ptr<juce::AudioFormatReader> reader(
            format.createReaderFor(new juce::MemoryInputStream(a.bytes, false), true));
        if (!reader || reader->lengthInSamples <= 0 || !std::isfinite(reader->sampleRate) || reader->sampleRate <= 0)
            return bad;
        if (reader->numChannels < 1 || reader->numChannels > 2 || reader->lengthInSamples / reader->sampleRate > 10)
            return Result::fail(label + " requires a mono or stereo WAV up to 10 seconds.");
    }
    return Result::ok();
}

Result UGCProcessor::PresetData::capture(UGCProcessor &p, int slot)
{
    if (!rig() && (!juce::isPositiveAndBelow(slot, slots) || p.kind(slot) != expected))
        return Result::fail(changed);
    if (rig())
    {
        tree = p.state.copyState();
        tree.setProperty("schema", 1, nullptr);
        tree.removeChild(tree.getChildWithName("GRAPH"), nullptr);
        packed = p.permutation.load();
    }
    else
    {
        tree = ValueTree("UGC_MODULE");
        tree.setProperty("kind", (int)expected, nullptr);
        for (const auto &sp : specs(expected))
            tree.setProperty(sp.key, p.state.getRawParameterValue(id(slot, expected, sp.key))->load(), nullptr);
        for (auto key : commonKeys)
            tree.setProperty("common_" + String(key), p.state.getRawParameterValue(commonId(slot, key))->load(), nullptr);
    }
    juce::ScopedLock lock(p.metadata);
    if (rig())
        for (int s = 0; s < slots; ++s)
        {
            kinds[s] = (int)p.kind(s);
            shown[s] = p.present(s);
            files[s] = p.assets[s];
        }
    else
        files[0] = p.assets[slot];
    return Result::ok();
}

void UGCProcessor::PresetData::encode(juce::OutputStream &out)
{
    const auto addAssets = [&](ValueTree &node, int index)
    {
        const bool nam = (int)node["kind"] == (int)Kind::nam;
        for (int w = 0; w < (nam ? 1 : 2); ++w)
        {
            const auto &a = files[index][w];
            node.setProperty("file" + String(w), a.filename, nullptr);
            node.setProperty(nam ? String("model") : "wav" + String(w), a.bytes.toBase64Encoding(), nullptr);
        }
    };
    if (rig())
    {
        ValueTree graph("GRAPH");
        juce::StringArray order;
        for (int s = 0; s < slots; ++s)
        {
            order.add(String((int)((packed >> (4 * s)) & 15)));
            ValueTree node("SLOT");
            node.setProperty("index", s, nullptr);
            node.setProperty("kind", kinds[s], nullptr);
            node.setProperty("visible", shown[s], nullptr);
            addAssets(node, s);
            graph.appendChild(node, nullptr);
        }
        graph.setProperty("order", order.joinIntoString(","), nullptr);
        tree.appendChild(graph, nullptr);
        tree.writeToStream(out);
        tree.removeChild(graph, nullptr);
    }
    else
    {
        addAssets(tree, 0);
        tree.writeToStream(out);
    }
}

Result UGCProcessor::PresetData::decode(const void *data, size_t bytes)
{
    ready = false;
    const size_t limit = rig() ? 128 : 96;
    if (!bytes || !data)
        return Result::fail("The preset is empty. Choose a saved file.");
    if (bytes > limit * MiB)
        return Result::fail("Preset exceeds the " + String((int)limit) + " MiB file limit.");
    const auto *start = static_cast<const unsigned char *>(data);
    Frame frame{start, start + bytes};
    if (!frame.node(0) || frame.pos != frame.end)
        return Result::fail(damaged);
    tree = ValueTree::readFromData(data, bytes);
    if (rig() && tree.hasType("UGC_MODULE"))
        return Result::fail("This is a pedal preset (.ugcp). Use PRESET > Load gear preset.");
    if (!rig() && tree.hasType("UGC_STATE"))
        return Result::fail("This is a whole rig (.ugc). Use OPEN RIG.");
    files = {};
    total = 0;
    if (!rig())
    {
        if (!tree.hasType("UGC_MODULE") || tree.getNumChildren() ||
            !integer(tree["kind"], 1, (int)Kind::count - 1))
            return Result::fail(damaged);
        const auto actual = (Kind)(int)tree["kind"];
        if (actual != expected)
            return Result::fail("This preset is for " + name(actual) + ". Select that pedal instead of " + name(expected) + ".");
        if (auto r = decodeAssets(tree, files[0], total); !r)
            return r;
        if (!usesAsset(expected) && total)
            return Result::fail("Unexpected WAV data in a " + name(expected) + " preset.");
        ready = true;
        return Result::ok();
    }
    if (!tree.hasType("UGC_STATE") || !tree.hasProperty("schema"))
        return Result::fail(damaged);
    if (!integer(tree["schema"], 1, 1))
        return Result::fail("Unsupported rig version. Open it with a compatible version of Ultra Gig Chain.");
    auto graph = tree.getChildWithName("GRAPH");
    const auto invalidGraph = Result::fail("Rig has missing or invalid slots or signal order. Choose another copy.");
    if (graph.getNumChildren() != slots || !graph["order"].isString())
        return invalidGraph;
    auto order = juce::StringArray::fromTokens(graph["order"].toString(), ",", "");
    if (order.size() != slots)
        return invalidGraph;
    packed = 0;
    std::array<bool, slots> seen{};
    for (int j = 0; j < slots; ++j)
    {
        const int s = order[j].getIntValue();
        if (s < 0 || s >= slots || order[j] != String(s) || seen[s])
            return invalidGraph;
        seen[s] = true;
        packed |= (uint64_t)s << (4 * j);
    }
    seen.fill(false);
    for (auto node : graph)
    {
        if (!node.hasType("SLOT") || node.getNumChildren() || !integer(node["index"], 0, slots - 1) ||
            !integer(node["kind"], 0, (int)Kind::count - 1) ||
            (!node["visible"].isBool() && !integer(node["visible"], 0, 1)))
            return invalidGraph;
        const int s = (int)node["index"];
        kinds[s] = (int)node["kind"];
        shown[s] = (bool)node["visible"];
        if (seen[s] || (shown[s] && kinds[s] == (int)Kind::empty))
            return invalidGraph;
        seen[s] = true;
        if (auto r = decodeAssets(node, files[s], total); !r)
            return Result::fail("Slot " + String(s + 1) + " / " + r.getErrorMessage());
        if (!usesAsset((Kind)kinds[s]) && (!files[s][0].bytes.isEmpty() || !files[s][1].bytes.isEmpty()))
            return invalidGraph;
    }
    tree.removeChild(graph, nullptr);
    ready = true;
    return Result::ok();
}

Result UGCProcessor::PresetData::apply(UGCProcessor &p, int slot)
{
    if (!ready)
        return Result::fail(damaged);
    ready = false;
    if (!rig())
    {
        if (!juce::isPositiveAndBelow(slot, slots) || p.kind(slot) != expected)
            return Result::fail(changed);
        if (auto r = validateModule(p, slot, expected, tree); !r)
            return r;
        if (usesAsset(expected))
        {
            juce::ScopedLock lock(p.metadata);
            for (int other = 0; other < slots; ++other)
                if (other != slot)
                    for (const auto &asset : p.assets[other])
                        total += asset.bytes.getSize();
            if (total > 64 * MiB)
                return Result::fail("Embedded files would exceed 64 MiB per rig. Clear unused IRs or models or use smaller files.");
            const bool different = files[0][0].bytes != p.assets[slot][0].bytes ||
                                   files[0][1].bytes != p.assets[slot][1].bytes;
            p.assets[slot].swap(files[0]);
            if (different)
            {
                ++p.revision[slot];
                p.modelStatus[slot].clear();
            }
        }
        p.applyModuleParameters(slot, tree);
        if (usesAsset(expected))
            p.notify();
        return Result::ok();
    }
    if (auto r = validateRig(p, tree); !r)
        return r;
    p.state.replaceState(tree);
    {
        juce::ScopedLock lock(p.metadata);
        p.assets.swap(files);
        for (int s = 0; s < slots; ++s)
        {
            p.types[s] = kinds[s];
            p.visible[s] = shown[s];
            ++p.revision[s];
            p.modelStatus[s].clear();
        }
        p.message = "Preset restored";
    }
    p.permutation = packed;
    p.rigOrigin = -1;
    ++p.restoredRigs;
    ++p.resetCounter;
    p.stateChanged = true;
    p.triggerAsyncUpdate();
    p.notify();
    return Result::ok();
}

Result UGCProcessor::PresetData::read(const juce::File &file)
{
    ready = false;
    if (file.isDirectory())
        return Result::fail("Select a preset file, not a folder.");
    if (!file.existsAsFile())
        return Result::fail("File not found. Check its location and access permissions.");
    juce::FileInputStream in(file);
    if (!in.openedOk())
        return Result::fail("Cannot read this file. Check permissions. " + in.getStatus().getErrorMessage());
    const auto size = in.getTotalLength();
    const int limit = rig() ? 128 : 96;
    if (size > limit * (juce::int64)MiB)
        return Result::fail("Preset exceeds the " + String(limit) + " MiB file limit.");
    if (size <= 0)
        return Result::fail("The preset is empty. Choose a saved file.");
    juce::MemoryBlock block((size_t)size);
    if (in.read(block.getData(), (int)size) != size || in.getTotalLength() != size)
        return Result::fail("Could not read the complete file. Check the disk and try again.");
    return decode(block.getData(), block.getSize());
}

Result UGCProcessor::PresetData::write(const juce::File &file)
{
    if (!tree.isValid())
        return Result::fail("No settings to save.");
    auto folder = file.getParentDirectory();
    if (!folder.isDirectory() || file.isDirectory())
        return Result::fail("Choose an existing folder and a file name.");
    if (!folder.hasWriteAccess() || (file.exists() && !file.hasWriteAccess()))
        return Result::fail("No write permission. Choose a writable folder or a new file name.");
    juce::TemporaryFile temp(file, juce::TemporaryFile::useHiddenFile);
    {
        juce::FileOutputStream out(temp.getFile());
        if (!out.openedOk())
            return Result::fail("Cannot create a file here. Check permissions. " + out.getStatus().getErrorMessage());
        encode(out);
        out.flush();
        if (out.getStatus().failed() || out.getPosition() != temp.getFile().getSize())
            return Result::fail("Write failed. Check free space and permissions. " + out.getStatus().getErrorMessage());
    }
    if (!temp.overwriteTargetFileWithTemporary())
        return Result::fail("Cannot replace this file. Check permissions or save under a new name.");
    return Result::ok();
}

Result UGCProcessor::saveModule(int s, const juce::File &file)
{
    if (!juce::isPositiveAndBelow(s, slots) || kind(s) == Kind::empty)
        return Result::fail(changed);
    PresetData data(kind(s));
    if (auto r = data.capture(*this, s); !r)
        return r;
    return data.write(file);
}

Result UGCProcessor::loadModule(int s, const juce::File &file)
{
    if (!juce::isPositiveAndBelow(s, slots) || kind(s) == Kind::empty)
        return Result::fail(changed);
    PresetData data(kind(s));
    if (auto r = data.read(file); !r)
        return r;
    return data.apply(*this, s);
}

Result UGCProcessor::savePreset(const juce::File &file)
{
    PresetData data;
    if (auto r = data.capture(*this, -1); !r)
        return r;
    return data.write(file);
}

Result UGCProcessor::loadPreset(const juce::File &file)
{
    PresetData data;
    if (auto r = data.read(file); !r)
        return r;
    return data.apply(*this, -1);
}

void UGCProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    PresetData data;
    data.capture(*this, -1);
    juce::MemoryOutputStream out(dest, false);
    data.encode(out);
}

Result UGCProcessor::restoreState(const void *bytes, int size)
{
    PresetData data;
    if (auto r = data.decode(bytes, (size_t)juce::jmax(0, size)); !r)
        return r;
    return data.apply(*this, -1);
}

void UGCProcessor::setStateInformation(const void *bytes, int size)
{
    if (auto r = restoreState(bytes, size); !r)
    {
        juce::ScopedLock lock(metadata);
        message = "Current chain retained. " + r.getErrorMessage();
    }
}
