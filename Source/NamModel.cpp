#include "NamModel.h"
#include <get_dsp.h>
#include <array>
#include <cmath>
#include <stdexcept>

namespace ugc
{
using Json = nlohmann::json;
struct NamFile::Data { Json model; };

namespace
{
void check(bool ok, const char *message = "Invalid or unsupported NAM model configuration.")
{
    if (!ok)
        throw std::runtime_error(message);
}

int dimension(const Json &j, int limit)
{
    check(j.is_number_integer() && j >= 1 && j <= limit);
    return j.get<int>();
}

// The core reads flat weights through unchecked iterators. Validate the complete
// topology before constructing any DSP, including models embedded in rig files.
size_t waveWeights(Json &config)
{
    check(config.at("head_scale").is_number());
    for (auto &item : config.items())
        check(item.key() == "layers" || item.key() == "head_scale" ||
              item.key() == "in_channels" || item.key() == "out_channels" ||
              ((item.key() == "head" || item.key() == "condition_dsp") && item.value().is_null()),
              "This WaveNet configuration is not supported. Choose a standard mono capture.");
    auto &layers = config.at("layers");
    check(layers.is_array() && !layers.empty() && layers.size() <= 4);
    int previous = 1, head = 0, history = 0;
    size_t count = 1; // final head scale
    for (auto &layer : layers)
    {
        const int c = dimension(layer.at("channels"), 32);
        // Newer exports spell out optional layers even when disabled.
        // Only the full-width path is used for uniform channel slicing.
        if (layer.contains("slimmable"))
        {
            const auto &slim = layer.at("slimmable");
            check(slim.is_null() || slim.at("method") == "slice_channels_uniform");
            layer.erase("slimmable");
        }
        for (auto &item : layer.items())
        {
            const auto &key = item.key();
            const auto &v = item.value();
            if ((key == "bottleneck" && v == c) ||
                ((key == "groups_input" || key == "groups_input_mixin") && v == 1) ||
                (key == "layer1x1" && v.at("active") == true && v.at("groups") == 1) ||
                (key == "head1x1" && v.at("active") == false && v.at("groups") == 1 &&
                 dimension(v.at("out_channels"), 32)) ||
                (key.ends_with("_film") && v.at("active") == false && v.at("groups") == 1 &&
                 v.at("shift").is_boolean()))
                continue;
            check(key == "input_size" || key == "condition_size" || key == "head_size" ||
                  key == "head_bias" || key == "channels" || key == "kernel_size" ||
                  key == "dilations" || key == "kernel_sizes" || key == "gating_mode" ||
                  key == "secondary_activation" || key == "activation" || key == "gated" || key == "head",
                  "This WaveNet variant is not supported. Choose a standard mono capture.");
        }
        check((!head || c == head) && dimension(layer.at("input_size"), 32) == previous &&
              dimension(layer.at("condition_size"), 1) == 1);
        const auto &d = layer.at("dilations");
        check(d.is_array() && !d.empty() && d.size() <= 32);
        check(layer.contains("kernel_size") != layer.contains("kernel_sizes"));
        if (layer.contains("kernel_sizes"))
            check(layer.at("kernel_sizes").is_array());
        auto field = [&](const char *key, size_t i) -> const Json & {
            const auto &v = layer.at(key);
            if (!v.is_array()) return v;
            check(v.size() == d.size());
            return v.at(i);
        };
        for (size_t i = 0; i < d.size(); ++i)
        {
            int k = dimension(layer.contains("kernel_size") ? layer.at("kernel_size") : field("kernel_sizes", i), 32);
            history += dimension(d.at(i), 8192) * (k - 1);
            check(history <= 32768, "WaveNet receptive field is too large.");
            const auto &a = field("activation", i);
            check(a == "Tanh" || a == "ReLU" || a == "LeakyReLU" || a == "Sigmoid" ||
                  a == "SiLU" || a == "Hardtanh" || a == "Softsign" ||
                  (a.is_object() && a.at("type") == "LeakyReLU" && a.at("negative_slope").is_number()),
                  "Unsupported WaveNet activation.");
            bool gated = layer.value("gated", false);
            if (layer.contains("gating_mode"))
            {
                const auto &mode = field("gating_mode", i);
                check(mode == "none" || mode == "gated");
                gated = mode == "gated";
                if (gated) check(field("secondary_activation", i) == "Sigmoid");
            }
            count += (gated ? 2 : 1) * c * (k * c + 2) + c * (c + 1);
        }
        int kernel = 1;
        bool bias;
        if (layer.contains("head") && !layer.at("head").is_null())
        {
            const auto &h = layer.at("head");
            head = dimension(h.at("out_channels"), 32);
            kernel = dimension(h.at("kernel_size"), 32);
            bias = h.at("bias").get<bool>();
            check(!h.contains("head_dilation") || dimension(h.at("head_dilation"), 1) == 1);
        }
        else
        {
            head = dimension(layer.at("head_size"), 32);
            bias = layer.at("head_bias").get<bool>();
        }
        count += c * previous + head * (c * kernel + int(bias));
        previous = c;
    }
    check(head == 1, "Only mono NAM captures are supported.");
    return count;
}
}

std::shared_ptr<const NamFile> NamFile::parse(const void *bytes, size_t size, std::string &error)
{
    try
    {
        check(bytes && size && size <= 8 * 1024 * 1024, "Use a non-empty .nam file up to 8 MiB.");
        auto result = std::make_shared<NamFile>();
        auto data = std::make_shared<Data>();
        auto begin = static_cast<const char *>(bytes);
        auto &j = data->model;
        j = Json::parse(begin, begin + size, [](int depth, auto, auto &) {
            check(depth <= 24, "NAM nesting limit exceeded.");
            return true;
        });
        check(j.is_object() && j.at("version").is_string());
        // A SlimmableContainer stores independent models in ascending capacity.
        // Load just the full-quality member and validate it as a standalone file.
        if (j.at("architecture") == "SlimmableContainer")
        {
            check(j.at("version") == "0.7.0");
            const auto &members = j.at("config").at("submodels");
            check(members.is_array() && !members.empty() && members.back().at("max_value") == 1);
            auto full = members.back().at("model");
            if (!full.contains("sample_rate") && j.contains("sample_rate"))
                full["sample_rate"] = j.at("sample_rate");
            j = std::move(full);
        }
        const auto version = j.at("version").get<std::string>();
        check(version.size() <= 16 && nam::is_version_supported(version) == nam::Supported::YES,
              "Unsupported NAM version. Use a compatible 0.5.x to 0.7.0 model.");
        result->architecture = j.at("architecture").get<std::string>();
        result->assumedRate = !j.contains("sample_rate") || j["sample_rate"].is_null() || j["sample_rate"] == -1;
        const double hz = result->assumedRate ? 48000 : j.at("sample_rate").get<double>();
        check(hz >= 32000 && hz <= 192000 && hz == std::floor(hz), "Unsupported NAM sample rate.");
        j["sample_rate"] = result->rate = (int)hz;
        auto &cfg = j.at("config");
        check(cfg.is_object() && (!cfg.contains("in_channels") || dimension(cfg.at("in_channels"), 1)) &&
              (!cfg.contains("out_channels") || dimension(cfg.at("out_channels"), 1)));
        size_t expected = 0;
        if (result->architecture == "WaveNet")
            expected = waveWeights(cfg);
        else if (result->architecture == "LSTM")
        {
            const int h = dimension(cfg.at("hidden_size"), 64);
            const int layers = dimension(cfg.at("num_layers"), 4);
            dimension(cfg.at("input_size"), 1);
            expected = h + 1;
            for (int i = 0; i < layers; ++i)
                expected += 4 * h * ((i ? h : 1) + h + 1) + 2 * h;
        }
        else if (result->architecture == "Linear")
            expected = dimension(cfg.at("receptive_field"), 8192) + int(cfg.at("bias").get<bool>());
        else
            check(false, "Unsupported NAM architecture. Use a mono WaveNet, LSTM or Linear capture.");
        const auto &weights = j.at("weights");
        check(weights.is_array() && weights.size() == expected && expected <= 131072,
              "Incorrect or excessive NAM weight count. Check the model export.");
        for (const auto &v : weights)
            check(v.is_number() && std::abs(v.get<double>()) <= 1.e6, "Invalid NAM weight.");
        // Metadata never controls routing, gain or model selection.
        j.erase("metadata");
        // Validate with the same parser used at inference time before replacing a
        // working file. Prewarming and rate setup stay on the preparation path.
        auto probe = nam::get_dsp(j, nam::DspLoadOptions{false});
        check(probe && probe->NumInputChannels() == 1 && probe->NumOutputChannels() == 1);
        result->data = data;
        error.clear();
        return result;
    }
    catch (const Json::exception &) { error = "Damaged or incomplete .nam file. Check the model export."; }
    catch (const std::exception &e) { error = e.what(); }
    return {};
}

namespace
{
// Streaming windowed sinc, with integer phase accumulation across host blocks.
// Each conversion uses eight samples of look-ahead, paid for in the host delay.
struct Interpolator
{
    static constexpr int taps = 16, phases = 256;
    float kernel[phases][taps]{};
    void prepare(double ratio)
    {
        constexpr double pi = 3.141592653589793;
        const double cutoff = std::min(1., ratio);
        for (int p = 0; p < phases; ++p)
        {
            double sum = 0;
            for (int i = 0; i < taps; ++i)
            {
                const double x = i - 7 - double(p) / phases;
                const double w = .42 + .5 * std::cos(pi * x / 8) + .08 * std::cos(pi * x / 4);
                kernel[p][i] = float(w * (x == 0 ? cutoff : std::sin(pi * cutoff * x) / (pi * x)));
                sum += kernel[p][i];
            }
            for (auto &k : kernel[p])
                k /= float(sum);
        }
    }
    float read(const float *ring, int64_t t, int rate) const
    {
        const int64_t base = t >= 0 ? t / rate : (t - rate + 1) / rate;
        const auto &coeff = kernel[(t - base * rate) * phases / rate];
        float y = 0;
        for (int i = 0; i < taps; ++i)
            y += ring[(base - 7 + i) & 31] * coeff[i];
        return y;
    }
};
}
struct NamModel::Impl
{
    struct Channel
    {
        std::unique_ptr<nam::DSP> dsp;
        float input[32]{}, output[32]{};
        int64_t hostIndex = 0, modelIndex = 0;
    } channels[2];
    Interpolator in, out;
    int host, model, delay = 0;
    static constexpr int block = 256;
    float source[block]{}, result[block]{};

    bool render(Channel &c, float *samples, int n)
    {
        float *src = source, *dest = result;
        if (host == model)
        {
            c.dsp->process(&samples, &dest, n);
            std::copy_n(dest, n, samples);
        }
        else
        {
            // Consume input once, run vector batches at capture rate, then
            // reconstruct precisely n host samples even for one-frame calls.
            int available[block]{}, count = 0;
            float converted[block * 8];
            auto next = c.modelIndex;
            for (int i = 0; i < n; ++i)
            {
                c.input[(c.hostIndex + i) & 31] = samples[i];
                while (next * host < (c.hostIndex + i + 1) * model)
                {
                    if (count == block * 8) return false;
                    converted[count++] = in.read(c.input, next * host - 8LL * model, model);
                    ++next;
                }
                available[i] = count;
            }
            for (int offset = 0; offset < count; offset += block)
            {
                int frames = std::min(block, count - offset);
                std::copy_n(converted + offset, frames, source);
                c.dsp->process(&src, &dest, frames);
                std::copy_n(dest, frames, converted + offset);
            }
            int read = 0;
            for (int i = 0; i < n; ++i)
            {
                while (read < available[i])
                    c.output[c.modelIndex++ & 31] = converted[read++];
                samples[i] = out.read(c.output, (c.hostIndex++ - delay + 8) * model, host);
            }
        }
        for (int i = 0; i < n; ++i)
            if (!(std::abs(samples[i]) <= 1.e6f)) return false;
        return true;
    }
};

NamModel::NamModel(const NamFile &file, double rate) : impl(std::make_unique<Impl>())
{
    check(rate >= 24000 && rate <= 192000, "NAM requires a host rate between 24 and 192 kHz.");
    auto &m = *impl;
    m.host = int(std::round(rate));
    m.model = file.rate;
    if (m.host != m.model)
    {
        m.delay = 8 + (8 * m.host + m.model - 1) / m.model;
        m.in.prepare(double(m.model) / m.host);
        m.out.prepare(double(m.host) / m.model);
    }
    for (auto &channel : m.channels)
    {
        channel.dsp = nam::get_dsp(file.data->model, nam::DspLoadOptions{false});
        channel.dsp->SetPrewarmOnReset(true);
        channel.dsp->Reset(m.model, Impl::block);
    }
}
NamModel::~NamModel() = default;
int NamModel::latency() const { return impl->delay; }
bool NamModel::process(float *left, float *right, int n) noexcept
{
    try
    {
        return n > 0 && n <= Impl::block && impl->render(impl->channels[0], left, n) &&
               impl->render(impl->channels[1], right, n);
    }
    catch (...) { return false; }
}
}
