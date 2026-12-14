#include "Core/Math/Vec4.h"
#include "mc/client/RenderDragon/Materials/MaterialResourceManager.h"
#include "mc/client/Renderdragon/Materials/MaterialUniformName.h"
#include "mc/client/Renderdragon/Materials/ShaderCodePlatform.h"
#include "mc/client/Renderdragon/Rendering/LightingModels.h"
#include "mc/client/bgfx/bgfx.h"
#include "mc/client/dragon/framerenderer/DeferredShadingParameters.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include <codecvt>
#include <cstdio>

#if defined(_WIN32)
#include "gui/Options.h"
#endif
#include "MinHook.h"
#include "api/Logger.h"
#include "api/memory/HookAPI.hpp"
#include <iostream>

void *resourcePackManager = nullptr;
dragon::framerenderer::DeferredShadingParameters *gDeferredParams = nullptr;

typedef bool (*PFN_ResourcePackManager_load)(void *This,
                                             const ResourceLocation &location,
                                             std::string &resourceStream);
PFN_ResourcePackManager_load ResourcePackManager_load = nullptr;

DeclareHook(readFile, std::string*, void *This, void *retstr,
            Core::PathView *path) {
  std::string *result = original(This, retstr, path);
  if (brd::Options::materialBinLoaderEnabled && brd::Options::redirectShaders &&
      resourcePackManager && ResourcePackManager_load && path) {
    try {
      const std::string p = path->getUtf8CString();
      if (p.size() >= 13 && p.find("data/renderer/materials/") != std::string::npos &&
          strncmp(p.c_str() + p.size() - 13, ".material.bin", 13) == 0) {

        std::string binPath =
            "renderer/materials/" + p.substr(p.find_last_of('/') + 1);
        ResourceLocation location(binPath);
        std::string out;

        bool success =
            ResourcePackManager_load(resourcePackManager, location, out);

        if (success && !out.empty() && result) {
          result->assign(out);
          Logger::log("Loaded %s", binPath.c_str());
        }
      }
    } catch (...) {}
  }
  return result;
}

DeclareHook(clientInstance_Update, __int64, void *This,
            unsigned __int8 isInitFinished) {
  using func_t = void *(*)(void *);
  static uintptr_t adrr = FindSignatures(
      // ClientInstance::getResourcePackManager
      "48 8B 89 A0 01 00 00 48 8B 01 48 8B 80 A0 00 00 00 48 8B 15 ? ? ? ? 48 FF E2 CC CC CC CC CC 48 8B 89 A0 01 00 00 48 8B 01 48 8B 80 A8 00 00 00",
      // 1.26.70 / 1.26.30 (wildcarding padding bytes)
      "48 8B 89 ? ? ? ? 48 8B 01 48 8B 80 ? ? ? ? 48 8B 15 ? ? ? ? 48 FF E2 ? ? ? ? ? 48 8B 89 ? ? ? ? 48 8B 01 48 8B 80 ? ? ? ? 48 8B 15 ? ? ? ? 48 FF E2",
      "48 8B 89 ? ? ? ? 48 8B 01 48 8B 80 ? ? ? ? 48 8B 15 ? ? ? ? 48 FF E2 CC CC CC CC CC 48 8B 89 ? ? ? ? 48 8B 01 48 8B 80 ? ? ? ? 48 8B 15 ? ? ? ? 48 FF E2",
      "48 8B 89 ? ? ? ? 48 8B 01 48 8B 80 ? ? ? ? 48 8B 15");

  if (adrr && !resourcePackManager && This) {
    auto func = reinterpret_cast<func_t>(adrr);
    if (func) {
      void* resMgr = func(This);
      if (resMgr && !IsBadReadPtr(resMgr, sizeof(void*))) {
        auto vptr = *reinterpret_cast<void***>(resMgr);
        if (vptr && !IsBadReadPtr(vptr, sizeof(void*) * 8)) {
          resourcePackManager = resMgr;
          ResourcePackManager_load = reinterpret_cast<PFN_ResourcePackManager_load>(vptr[3]);
          Logger::log("ResourcePackManager resolved: %p", resourcePackManager);
        }
      }
    }
  }

  return original(This, isInitFinished);
}

using dragon::materials::MaterialResourceManager;

typedef void (*PFN_mce_framebuilder_BgfxFrameBuilder_discardFrame)(
    uintptr_t This, bool waitForPreviousFrame);
typedef void (*PFN_dragon_materials_BgfxFrameBuilder_reloadMaterial)(
    uintptr_t This);

PFN_mce_framebuilder_BgfxFrameBuilder_discardFrame discardFrame = nullptr;
PFN_dragon_materials_BgfxFrameBuilder_reloadMaterial reloadMaterial = nullptr;

// mce::framebuilder::BgfxFrameBuilder::endFrame
DeclareHook(mce_framebuilder_BgfxFrameBuilder_endFrame, void, uintptr_t This,
            uintptr_t frameBuilderContext) {
  if (brd::Options::reloadShadersAvailable && brd::Options::reloadShaders) {
    brd::Options::reloadShaders = false;
    if (reloadMaterial) {
      reloadMaterial(This);
    }
  }
  original(This, frameBuilderContext);
}

// 50/51 1.26
DeclareHook(HOOK1, bool, int64_t a1) {
  if (brd::Options::forceEnableVibrantVisuals && a1) {
    *(bool *)(a1 + 48) = 1;
    *(bool *)(a1 + 49) = 1;
    *(bool *)(a1 + 50) = 1;
    *(bool *)(a1 + 51) = 0;
    *(bool *)(a1 + 52) = 1;
    return true;
  }
  return original(a1);
}

void initMCHooks() {

  reloadMaterial =
      (PFN_dragon_materials_BgfxFrameBuilder_reloadMaterial)FindSignatures(
          "C6 81 ? ? ? ? 01 C3 CC CC CC CC CC CC CC CC 55 41 57 41 56 41 55 41 54 56 57 53 48 81 EC ? ? 00 00 48 8D AC 24 80 00 00 00 0F 29 B5",
          // 1.26.30 / 1.26.20
          "55 41 57 41 56 41 55 41 54 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24 ? ? ? ? 0F 29 75",
          "C6 81 ? ? ? ? ? C3 CC CC CC CC CC CC CC CC 55 41 57 41 56 41 55 41 54 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24",
          // 1.21.130
          "48 83 EC 28 48 8B 41 ? 4C 8D 05 ? ? ? ? 48 8D 15",
          "C6 81 ? ? ? ? ? C3 CC CC CC CC CC CC CC CC 48 83 EC 28 48 8B 41 "
          "? 4C 8D 05 ? ? ? ? 48 8D 15 ? ? ? ? 48 8D 4C 24 ? 4C 8B 48 ? 49 "
          "81 C1 08 03 00 00 E8 ? ? ? ? B8 01 00 00 00 48 83 C4 28 C3");
  if (!reloadMaterial) {
    Logger::log("reloadMaterial not found");
  }

  TrySigHook(clientInstance_Update,
             "55 41 57 41 56 41 55 41 54 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24 ? ? ? ? 48 C7 45 ? FE FF FF FF 89 D3 48 89 CE 48 8D B9",
             // 1.26.70 / 1.26.30 / 1.26.40+ (wildcarding stack init, retaining unique 89 D3 48 89 CE)
             "55 41 57 41 56 41 55 41 54 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24 ? ? ? ? ? ? ? ? ? ? ? ? 89 D3 48 89 CE",
             "55 41 57 41 56 41 55 41 54 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24 ? ? ? ? 48 C7 85 ? ? ? ? ? ? ? ? 89 D3 48 89 CE 48 8B 01",
             "55 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24 ? ? ? ? ? ? ? ? ? ? ? ? 89 D3 48 89 CE",
             "55 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24 ? ? ? ? 48 C7 85 ? ? ? ? ? ? ? ? 89 D3 48 89 CE 48 8B 01",
             // 1.26.10 / 1.21.111
             "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 56 41 57 48 8D "
             "AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 44 0F B6 FA",
             "48 89 5C 24 ? 48 89 74 24 ? 55 57 41 54 41 56 41 57 48 8D AC 24 "
             "? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? "
             "? ? 44 0F B6 FA 48 8B F9 33 DB");

  TrySigHook(readFile,
             "55 41 56 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24 ? ? ? ? 0F 29 75 60 48 C7 45 ? FE FF FF FF 48 89 D7 48 89 CE 0F 57 C0",
             // 1.26.70 / 1.26.30 / 1.26.40+
             "55 41 57 41 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24 ? ? ? ? ? ? ? ? ? ? ? ? 48 89 D6 41 0F 10",
             "55 41 57 41 56 41 55 41 54 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24 ? ? ? ? ? ? ? ? ? ? ? ? 48 89 D6 41 0F 10",
             "55 41 57 41 56 57 53 48 81 EC ? ? ? ? 48 8D AC 24 ? ? ? ? 48 C7 85 ? ? ? ? ? ? ? ? 48 89 D6 41 0F 10 00",
             "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 41 0F 10",
             "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 41 0F 10",
             "40 53 48 83 EC ? 41 0F 10 00 48 8B DA",
             "40 53 48 83 EC ? 48 8B DA 48 8D 54 24");

  TrySigHook(mce_framebuilder_BgfxFrameBuilder_endFrame,
             "55 56 57 48 83 EC ? 48 8D 6C 24 ? 48 C7 45 ? FE FF FF FF 8B 81 ? ? 00 00 85 C0",
             // 1.26.30 / 1.26.40+ (retaining 48 29 C4 48 8D AC 24)
             "55 41 57 41 56 41 55 41 54 56 57 53 B8 ? ? ? ? E8 ? ? ? ? 48 29 C4 48 8D AC 24",
             "55 41 57 41 56 41 55 41 54 56 57 53 B8 ? ? ? ? E8 ? ? ? ? 48 29 C4 48 8D AC 24 ? ? ? ? 44 0F 29 8D ? ? ? ? 44 0F 29 85 ? ? ? ? 0F 29 BD ? ? ? ? 0F 29 B5 ? ? ? ? 48 C7 85 ? ? ? ? ? ? ? ? 48 89 95 ? ? ? ? 48 89 8D",
             // 1.26.20 / 1.26.10
             "55 41 57 41 56 41 55 41 54 56 57 53 B8 ? ? ? ? E8 ? ? ? ? 48 29 C4 48 8D AC 24 ? ? ? ? 66 44 0F 29 95",
             "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? "
             "? B8 ? ? ? ? E8 ? ? ? ? 48 2B E0 0F 29 B4 24 ? ? ? ? 0F 29 BC 24 "
             "? ? ? ? 44 0F 29 84 24 ? ? ? ? 44 0F 29 8C 24 ? ? ? ? 48 8B 05",
             // 1.26.0 / 1.21.130 / 1.21.120
             "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? "
             "? B8 A0 1D 00 00",
             "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? "
             "? B8 20 1D 00 00",
             "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? "
             "? B8 10 1D 00 00");

  TrySigHook(HOOK1,
             "80 79 ? ? 74 03 31 C0 C3 0F B6 41 ? C3 CC CC 88 51",
             // 1.26.20
             "80 79 ? ? 74 ? 31 C0 C3 0F B6 41 ? C3 CC CC 88 51",
             // 1.21.100
             "80 79 ? ? 75 ? 80 79 ? ? 74 ? B0 01 C3 32 C0 C3 CC CC CC CC CC "
             "CC CC CC CC CC CC CC CC CC 88 51 ? C3");
}
