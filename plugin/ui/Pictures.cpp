// Bluesglow – the pictures as textures
#include "Pictures.hpp"

#include "Assets.hpp"

#include "nanovg.h"

#include <cstdio>
#include <vector>

// stb_image, as DPF names it in its NanoVG (dpf/dgl/src/nanovg/nanovg.c)
extern "C" unsigned char* dpf_stbi_load_from_memory(const unsigned char* buffer, int len, int* x, int* y, int* n, int channels);
extern "C" void dpf_stbi_image_free(void* data);

namespace bf::ui {

namespace {

constexpr double kKeep = 20.0;          // seconds a large picture stays without being shown
constexpr int kLarge = 1000 * 500;      // pixels

struct Pixels {
    unsigned char* data = nullptr;
    int w = 0, h = 0;
    Pixels(const std::string& file, int channels)
    {
        if (const Asset* a = findAsset(file)) {
            int n = 0;
            data = dpf_stbi_load_from_memory(a->data, static_cast<int>(a->size()), &w, &h, &n, channels);
        }
    }
    ~Pixels() { if (data) dpf_stbi_image_free(data); }
    Pixels(const Pixels&) = delete;
    Pixels& operator=(const Pixels&) = delete;
};

} // namespace

Picture Pictures::load(const std::string& name)
{
    Picture p;
    const Pixels colour(name + ".jpg", 4);
    if (!colour.data) {
        std::fprintf(stderr, "Bluesglow: picture \"%s\" is missing\n", name.c_str());
        ++missing_;
        return p;
    }
    const Pixels opacity(name + ".a.png", 1);
    if (opacity.data && opacity.w == colour.w && opacity.h == colour.h) {
        // multiplied by the opacity: otherwise the edges would get a rim when the picture is scaled
        const size_t n = static_cast<size_t>(colour.w) * static_cast<size_t>(colour.h);
        for (size_t i = 0; i < n; ++i) {
            const unsigned a = opacity.data[i];
            unsigned char* const c = colour.data + 4 * i;
            for (int k = 0; k < 3; ++k) c[k] = static_cast<unsigned char>((c[k] * a + 127) / 255);
            c[3] = static_cast<unsigned char>(a);
        }
    }
    p.w = colour.w;
    p.h = colour.h;
    p.image = nvgCreateImageRGBA(vg_, p.w, p.h, NVG_IMAGE_GENERATE_MIPMAPS | NVG_IMAGE_PREMULTIPLIED, colour.data);
    return p;
}

const Picture& Pictures::get(const char* name, double now)
{
    auto it = pictures_.find(name);
    if (it == pictures_.end()) it = pictures_.emplace(name, load(name)).first;
    it->second.used = now;
    return it->second;
}

void Pictures::tidy(double now)
{
    if (now < tidied_ + 5.0) return;
    tidied_ = now;
    for (auto it = pictures_.begin(); it != pictures_.end();) {
        const Picture& p = it->second;
        if (p.image != 0 && p.w * p.h >= kLarge && now > p.used + kKeep) {
            nvgDeleteImage(vg_, p.image);
            it = pictures_.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace bf::ui
