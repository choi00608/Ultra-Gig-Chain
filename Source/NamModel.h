#pragma once
#include <cstddef>
#include <memory>
#include <string>

namespace ugc
{
// Immutable, validated model data can be shared by duplicates. DSP history cannot.
class NamFile
{
public:
    static std::shared_ptr<const NamFile> parse(const void *, size_t, std::string &error);
    std::string architecture;
    int rate = 48000;
    bool assumedRate = false;

private:
    struct Data;
    std::shared_ptr<const Data> data;
    friend class NamModel;
};

class NamModel
{
public:
    explicit NamModel(const NamFile &, double hostRate);
    ~NamModel();
    int latency() const;
    bool process(float *left, float *right, int frames) noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
