// dxvk.conf parser: Config::getUserConfig() (src/util/config/config.cpp) reads the file
// named by $DXVK_CONFIG_FILE line by line ([exe] sections, key = value, quoted strings),
// then the typed getters dxvk's option structs use parse the values (bool, int32_t, float,
// Tristate, std::string). The input is written to one scratch file in $TMPDIR (rewritten
// for every input) and DXVK_CONFIG_FILE points at it; DXVK_CONFIG is unset so the env
// route adds nothing between inputs.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include "config/config.h"
#include "log/log.h"

using namespace dxvk;

// Each dxvk DLL defines the logger singleton in its *_main.cpp; this harness is the
// "DLL" here. Its constructor reads DXVK_LOG_LEVEL/DXVK_LOG_PATH, so set them first
// (static initializers run in declaration order within one translation unit).
static const int g_logEnv = (setenv("DXVK_LOG_LEVEL", "none", 1), setenv("DXVK_LOG_PATH", "none", 1), 0);
namespace dxvk { Logger Logger::s_instance("dxvk.log"); }

static std::string g_path;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  unsetenv("DXVK_CONFIG");
  const char* tmp = getenv("TMPDIR");
  std::string templ = std::string(tmp && *tmp ? tmp : "/tmp") + "/dxvk-conf-XXXXXX";
  int fd = mkstemp(&templ[0]);
  if (fd < 0)
    abort();
  close(fd);
  g_path = templ;
  setenv("DXVK_CONFIG_FILE", g_path.c_str(), 1);
  return 0;
}

// Real option names with the types dxvk reads them as (src/dxvk/dxvk_options.cpp,
// src/d3d9/d3d9_options.cpp, src/d3d11/d3d11_options.cpp, src/dxgi/dxgi_options.cpp).
static const char* kBool[]   = { "dxvk.enableGraphicsPipelineLibrary", "d3d11.relaxedBarriers",
                                 "d3d9.strictConstantCopies", "dxgi.deferSurfaceCreation",
                                 "d3d9.lenientClear", "dxvk.trackPipelineLifetime" };
static const char* kInt[]    = { "dxgi.maxFrameRate", "d3d9.shaderModel", "d3d11.samplerAnisotropy",
                                 "dxvk.numCompilerThreads", "dxgi.maxDeviceMemory", "d3d9.maxAvailableMemory" };
static const char* kFloat[]  = { "d3d11.samplerLodBias", "d3d9.samplerLodBias", "dxvk.lowLatencyOffset" };
static const char* kTri[]    = { "dxvk.tearFree", "d3d9.floatEmulation", "dxvk.enableAsync",
                                 "dxvk.useRawSsbo", "dxgi.syncInterval" };
static const char* kString[] = { "dxgi.customVendorId", "dxgi.customDeviceId", "dxgi.customDeviceDesc",
                                 "dxvk.hud", "d3d9.deviceLossOnFocusLoss" };

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  FILE* f = fopen(g_path.c_str(), "wb");
  if (!f)
    abort();
  if (size)
    fwrite(data, 1, size, f);
  fclose(f);

  Config config = Config::getUserConfig();
  // Unsigned sink: wraps instead of overflowing; floats are compared, never
  // converted to int (an out-of-range float->int cast is UB in the harness).
  volatile unsigned sink = 0;
  for (auto k : kBool)   sink += config.getOption<bool>(k, false);
  for (auto k : kInt)    sink += unsigned(config.getOption<int32_t>(k, 0));
  for (auto k : kFloat) {
    float v = config.getOption<float>(k, 0.0f);
    sink += (v > 0.0f);
  }
  for (auto k : kTri)    sink += unsigned(config.getOption<Tristate>(k, Tristate::Auto));
  for (auto k : kString) sink += unsigned(config.getOption<std::string>(k, "").size());
  config.logOptions();
  (void)sink;
  return 0;
}
