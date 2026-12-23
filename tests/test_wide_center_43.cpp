#include "gpucompose.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

static uint32_t Rgb(uint32_t c) { return c & 0xFFFFFFu; }

static std::vector<uint32_t> Capture(SDL_Renderer* r, int w, int h)
{
    std::vector<uint32_t> p((size_t)w * h);
    assert(SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, p.data(), w * 4) == 0);
    return p;
}

int main()
{
    assert(SDL_Init(0) == 0);
    g_mergedAspect = 0.0f;

    // 1. MergedWideX maps the centered 4:3 screen rect to [0, wideW] when centerOnly is true.
    {
        const int outW = 1920, outH = 1080, wideW = 1440;
        const MergedView v = MergedMakeView(outW, outH);
        assert(std::fabs(MergedWideX(v.originX, wideW, outW, outH, true) - 0.0f) < 0.01f);
        assert(std::fabs(MergedWideX(v.originX + 128.0f * v.unit, wideW, outW, outH, true) - 720.0f) < 0.01f);
        assert(std::fabs(MergedWideX(v.originX + 256.0f * v.unit, wideW, outW, outH, true) - 1440.0f) < 0.01f);
    }

    // 2. Landscape 1920x1080 with centerOnly 4:3 high-res 3D (both CPU MergedCompose and GPU GpuCompositor):
    //    - upscaled 3D fills [240, 1680)
    //    - sidebars [0, 240) and [1680, 1920) remain black (no stretching, no white fade leak)
    //    - 2D UI stays on top of 3D; LAYER_3D is replaced by high-res WideImage
    //    - wideOnly items are hidden
    {
        const int outW = 1920, outH = 1080;
        const int wideW = 1440, wideH = 1080;
        std::vector<uint32_t> widePx((size_t)wideW * wideH, 0xFF108020u);
        for (int y = 0; y < wideH; ++y)
            for (int x = wideW / 2; x < wideW; ++x)
                widePx[(size_t)y * wideW + x] = 0xFF2040C0u;

        std::vector<uint32_t> topPx(256 * 192, 0xFF801010u);
        std::vector<uint8_t> topFlags(256 * 192, 0x40u); // LAYER_3D
        // Put a 2D BG1 strip across row 10 and a blank black-backdrop row at row 20.
        for (int x = 0; x < 256; ++x)
        {
            topPx[10 * 256 + x] = 0xFFF0E010u;
            topFlags[10 * 256 + x] = 0x02u; // LAYER_BG1
            topPx[20 * 256 + x] = 0xFF000000u;
            topFlags[20 * 256 + x] = 0x00u; // LAYER_BACKDROP (blank row)
        }
        std::vector<uint32_t> botPx(256 * 192, 0xFF00FFFFu);
        ScreenImage screens[2] = {
            { topPx.data(), topFlags.data() },
            { botPx.data(), nullptr },
        };

        Scene scene;
        scene.wide = true;
        scene.bgColor = 0x000000u;
        scene.items.push_back(FullScreen(0));
        Element wideOnlyItem = Crop(1, 0, 0, 16, 16);
        wideOnlyItem.dx = -20; wideOnlyItem.dy = 10;
        wideOnlyItem.wideOnly = true;
        scene.items.push_back(wideOnlyItem);

        WideImage wide;
        wide.pixels = widePx.data();
        wide.w = wideW;
        wide.h = wideH;
        wide.centerOnly = true;

        auto verifyFrame = [&](const std::vector<uint32_t>& out, bool whiteFade) {
            // Sidebars remain black (and wideOnly item at dx=-20 is not drawn).
            assert(Rgb(out[540 * outW + 10]) == 0x000000u);
            assert(Rgb(out[540 * outW + 239]) == 0x000000u);
            assert(Rgb(out[540 * outW + 1680]) == 0x000000u);
            assert(Rgb(out[540 * outW + 1910]) == 0x000000u);
            assert(Rgb(out[80 * outW + 160]) == 0x000000u);

            if (!whiteFade)
            {
                // Inside 4:3 rect: left half shows high-res green, right half shows high-res blue (not top's 1x red).
                assert(Rgb(out[540 * outW + 400]) == 0x108020u);
                assert(Rgb(out[540 * outW + 1500]) == 0x2040C0u);
                // 2D BG1 row (sy=10 -> y ~ 59) still renders on top of 3D.
                assert(Rgb(out[59 * outW + 400]) == 0xF0E010u);
                // Blank black-backdrop wipe row (sy=20 -> y ~ 115) clears 4:3 world to black.
                assert(Rgb(out[115 * outW + 400]) == 0x000000u);
            }
            else
            {
                // White fade applies only inside 4:3 rect, never lightening black bars.
                assert(Rgb(out[540 * outW + 400]) == 0xFFFFFFu);
            }
        };

        // CPU compositor check
        std::vector<uint32_t> cpuOut;
        MergedCompose(scene, screens, outW, outH, cpuOut, false, &wide);
        verifyFrame(cpuOut, false);

        wide.fadeMode = 1;
        wide.fade = 16;
        MergedCompose(scene, screens, outW, outH, cpuOut, false, &wide);
        verifyFrame(cpuOut, true);

        // GPU compositor check (via SDL software renderer)
        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, outW, outH, 32, SDL_PIXELFORMAT_ARGB8888);
        assert(surf);
        SDL_Renderer* ren = SDL_CreateSoftwareRenderer(surf);
        assert(ren);
        GpuCompositor gpu(ren);

        wide.fadeMode = 0;
        wide.fade = 0;
        gpu.Draw(scene, screens, outW, outH, false, &wide);
        verifyFrame(Capture(ren, outW, outH), false);

        wide.fadeMode = 1;
        wide.fade = 16;
        gpu.Draw(scene, screens, outW, outH, false, &wide);
        verifyFrame(Capture(ren, outW, outH), true);

        SDL_DestroyRenderer(ren);
        SDL_FreeSurface(surf);
    }

    // 3. Portrait/letterboxed 640x960 with centerOnly 4:3 high-res 3D:
    //    4:3 rect is 640x480 centered at y in [240, 720).
    {
        const int outW = 640, outH = 960;
        std::vector<uint32_t> widePx(640 * 480, 0xFF336699u);
        std::vector<uint32_t> topPx(256 * 192, 0xFF000000u);
        std::vector<uint8_t> topFlags(256 * 192, 0x40u);
        ScreenImage screens[2] = { { topPx.data(), topFlags.data() }, { topPx.data(), nullptr } };

        Scene scene;
        scene.wide = true;
        scene.bgColor = 0x000000u;
        scene.items.push_back(FullScreen(0));

        WideImage wide;
        wide.pixels = widePx.data();
        wide.w = 640;
        wide.h = 480;
        wide.centerOnly = true;

        std::vector<uint32_t> out;
        MergedCompose(scene, screens, outW, outH, out, false, &wide);
        assert(Rgb(out[100 * outW + 320]) == 0x000000u);
        assert(Rgb(out[480 * outW + 320]) == 0x336699u);
        assert(Rgb(out[860 * outW + 320]) == 0x000000u);
    }

    std::cout << "Center-only 4:3 high-res 3D: CPU and GPU compositors keep sidebars black, replace LAYER_3D, preserve 2D, and scope wipes/fades to 4:3.\n";
    SDL_Quit();
    return 0;
}
