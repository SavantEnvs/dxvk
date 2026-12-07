#!/usr/bin/env bash
#
# mayhem/build.sh — build dxvk's shader front-end, shader-validator and config fuzz harnesses
# and the dxbc-spirv unit tests.
#
# dxvk parses all application-supplied shader bytecode (D3D9 SM1-3 tokens, D3D10/11 DXBC
# containers) and its on-disk shader-cache IR in the statically linked subprojects/dxbc-spirv
# library. That library needs no Vulkan device, so it is compiled here straight from the
# submodule sources (the same file list and -DDXBC_SPV_ENABLE_* defines as its meson.build),
# instrumented with $SANITIZER_FLAGS, and linked into each harness.
# Asserts stay ON (no -DNDEBUG): meson's default b_ndebug=false keeps them on in dxvk's own
# release builds too, so an assert an input can reach aborts in shipped dxvk.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
LIB=subprojects/dxbc-spirv
[ -f "$LIB/submodules/spirv_headers/include/spirv/unified1/spirv.hpp" ] || {
  echo "subprojects/dxbc-spirv (and its spirv_headers submodule) missing: check out submodules recursively" >&2
  exit 1
}
for d in include/native/directx include/vulkan/include include/spirv/include; do
  [ -d "$d" ] && [ -n "$(ls -A "$d")" ] || { echo "submodule $d missing: check out submodules recursively" >&2; exit 1; }
done
OUT="$SRC/mayhem/build"          # gitignored (mayhem/.gitignore)
# SanCov on every fuzzed object (library + harness), not just the harness link: without it the
# fuzzer sees no edges in the library. Unconditional, also when SANITIZER_FLAGS is empty.
COV="-fsanitize=fuzzer-no-link"
DEFS="-DDXBC_SPV_ENABLE_SM3 -DDXBC_SPV_ENABLE_SM5 -DDXBC_SPV_ENABLE_SPIRV"
LIB_SRCS=$(ls $LIB/sm3/*.cpp $LIB/dxbc/*.cpp $LIB/spirv/*.cpp $LIB/ir/*.cpp $LIB/ir/passes/*.cpp $LIB/util/*.cpp)

# compile_lib <objdir> <flags...>: one object per library source, in parallel, then an archive.
compile_lib() {
  local dir="$1"; shift
  mkdir -p "$dir"
  printf '%s\n' $LIB_SRCS | FLAGS="$*" DIR="$dir" xargs -P "$MAYHEM_JOBS" -I{} sh -c \
    'o="$DIR/$(echo {} | tr / _).o"; $CXX -std=c++17 -fno-exceptions $FLAGS -c {} -o "$o"'
  rm -f "$dir/libdxbc_spv.a"
  ar rcs "$dir/libdxbc_spv.a" "$dir"/*.o
}

# 1) dxbc-spirv, sanitized + DWARF 3, for the harnesses.
compile_lib "$OUT/fuzz" -O1 $COV $SANITIZER_FLAGS $DEBUG_FLAGS $DEFS

# 1b) dxvk's own util library (src/util/meson.build file list; logger, config parser, COM
#     helpers) and the D3D9 shader validator, sanitized, with the native include layout
#     meson.build uses on Linux (include/native/{,windows,directx}). -I src/util stands in for
#     the per-target include dir meson adds (com/ headers include "../util/thread.h").
DXVK_INC="-Iinclude -Iinclude/vulkan/include -Iinclude/spirv/include -Iinclude/native
  -Iinclude/native/windows -Iinclude/native/directx -I$LIB -Isrc/util"
DXVK_ARGS="-msse -msse2 -msse3 -mfpmath=sse"
UTIL_SRCS="util_env.cpp util_string.cpp util_file.cpp util_flush.cpp util_gdi.cpp util_luid.cpp
  util_matrix.cpp util_shared_res.cpp util_sleep.cpp util_unmap.cpp thread.cpp
  com/com_destruction_notifier.cpp com/com_guid.cpp com/com_private_data.cpp config/config.cpp
  log/log.cpp log/log_debug.cpp sha1/sha1_util.cpp sync/sync_recursive.cpp sync/sync_scoped.cpp"
mkdir -p "$OUT/dxvk"
{ printf 'src/util/%s\n' $UTIL_SRCS; echo src/d3d9/d3d9_shader_validator.cpp; } |
  FLAGS="-O1 $COV $DXVK_ARGS $SANITIZER_FLAGS $DEBUG_FLAGS $DXVK_INC" DIR="$OUT/dxvk" xargs -P "$MAYHEM_JOBS" -I{} sh -c \
    'o="$DIR/$(echo {} | tr / _).o"; $CXX -std=c++17 $FLAGS -c {} -o "$o"'
$CC -O1 $COV $SANITIZER_FLAGS $DEBUG_FLAGS -c src/util/sha1/sha1.c -o "$OUT/dxvk/src_util_sha1_sha1.c.o"
rm -f "$OUT/dxvk/libdxvk_util.a"
ar rcs "$OUT/dxvk/libdxvk_util.a" "$OUT"/dxvk/*.o

# 2) Harnesses: libFuzzer binary + standalone reproducer each.
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"
for h in fuzz_sm3_compile fuzz_dxbc_compile fuzz_ir_deserialize fuzz_disasm; do
  $CXX -std=c++17 -O1 $COV $SANITIZER_FLAGS $DEBUG_FLAGS $DEFS -I"$LIB" -c "mayhem/harnesses/$h.cpp" -o "$OUT/$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/$h.o" "$OUT/lsan_off.o" \
    "$OUT/fuzz/libdxbc_spv.a" -o "$SRC/$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/standalone_main.o" "$OUT/$h.o" "$OUT/lsan_off.o" \
    "$OUT/fuzz/libdxbc_spv.a" -o "$SRC/$h-standalone"
done
for h in fuzz_shader_validator fuzz_config; do
  $CXX -std=c++17 -O1 $COV $DXVK_ARGS $SANITIZER_FLAGS $DEBUG_FLAGS $DXVK_INC -Isrc/d3d9 -c "mayhem/harnesses/$h.cpp" -o "$OUT/$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/$h.o" "$OUT/lsan_off.o" \
    "$OUT/dxvk/libdxvk_util.a" "$OUT/fuzz/libdxbc_spv.a" -lpthread -ldl -o "$SRC/$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/standalone_main.o" "$OUT/$h.o" "$OUT/lsan_off.o" \
    "$OUT/dxvk/libdxvk_util.a" "$OUT/fuzz/libdxbc_spv.a" -lpthread -ldl -o "$SRC/$h-standalone"
done

# 3) dxbc-spirv's own unit tests (tests/meson.build: test_dxbc_spv), normal flags.
compile_lib "$OUT/test" -O2 $COVERAGE_FLAGS $DEFS
TEST_SRCS="test_main.cpp ir/test_ir_builder.cpp ir/test_ir_input_map.cpp ir/test_ir_op.cpp
  ir/test_ir_serialize.cpp ir/test_ir_type.cpp ir/test_ir_type_propagation.cpp
  util/test_util_small_vector.cpp util/test_util_vle.cpp dxbc/test_dxbc_common.cpp
  dxbc/test_dxbc_signature.cpp"
$CXX -std=c++17 -fno-exceptions -O2 $COVERAGE_FLAGS $DEFS $(printf "$LIB/tests/%s " $TEST_SRCS) \
  "$OUT/test/libdxbc_spv.a" $COVERAGE_FLAGS -o "$OUT/test_dxbc_spv"
echo "build.sh: done"
