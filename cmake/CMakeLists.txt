cmake_minimum_required(VERSION 3.22)
project(NRDependencies LANGUAGES C CXX)
set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS OFF)
set(RN "${CMAKE_CURRENT_SOURCE_DIR}/../external/rnnoise-windows")
add_library(rnnoise SHARED "${RN}/src/denoise.c" "${RN}/src/celt_lpc.c" "${RN}/src/pitch.c" "${RN}/src/rnn.c" "${RN}/src/rnn_data.c" "${RN}/src/kiss_fft.c" "${RN}/src/rnn_reader.c")
target_include_directories(rnnoise PRIVATE "${RN}/include")
# The upstream header checks WIN32, not _WIN32. MSVC defines only _WIN32.
target_compile_definitions(rnnoise PRIVATE WIN32 RNNOISE_BUILD DLL_EXPORT)
set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
set(ENABLE_AVX OFF CACHE BOOL "" FORCE)
set(ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(ENABLE_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SPECBLEACH_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(../external/libspecbleach specbleach)

if(MSVC)
 target_compile_options(libspecbleach PRIVATE /experimental:c11atomics)
endif()

set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DISABLE_FORTRAN ON CACHE BOOL "" FORCE)
set(ENABLE_AVX OFF CACHE BOOL "" FORCE)
add_subdirectory(../external/fftw-3.3.10 fftw)
set(WD "${CMAKE_CURRENT_SOURCE_DIR}/../external/wdsp_upstream/wdsp 2.11/Source")
file(GLOB WD_SOURCES "${WD}/*.c")
list(FILTER WD_SOURCES EXCLUDE REGEX "/nnr\.c$")
add_library(wdsp SHARED ${WD_SOURCES} ../src/wdsp_af.c ../src/nrkernels.c)
target_include_directories(wdsp PRIVATE "${WD}")
target_compile_definitions(wdsp PRIVATE _CRT_SECURE_NO_WARNINGS _USE_MATH_DEFINES)
target_compile_options(wdsp PRIVATE /wd4244 /wd4267 /wd4996)
target_link_libraries(wdsp PRIVATE fftw3 avrt winmm)

# Modern loader-only engine: supplied small/large models use the main graph,
# with concatenated 1536-input output heads. SSE2 is baseline on Windows x64.
set(RNM "${CMAKE_CURRENT_SOURCE_DIR}/../external/rnnoise-modern")
add_library(rnnoise_modern SHARED
 "${RNM}/src/denoise.c" "${RNM}/src/rnn.c" "${RNM}/src/pitch.c"
 "${RNM}/src/kiss_fft.c" "${RNM}/src/celt_lpc.c" "${RNM}/src/nnet.c"
 "${RNM}/src/nnet_default.c" "${RNM}/src/parse_lpcnet_weights.c"
 "${RNM}/src/rnnoise_data.c" "${RNM}/src/rnnoise_tables.c")
target_include_directories(rnnoise_modern PRIVATE "${RNM}/src" "${RNM}/include")
target_compile_definitions(rnnoise_modern PRIVATE WIN32 RNNOISE_BUILD DLL_EXPORT _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS __SSE2__ USE_WEIGHTS_FILE)
set_target_properties(rnnoise_modern PROPERTIES OUTPUT_NAME "rnnoise-modern")

# Test-only unity gain probe; never copied to the portable runtime.
add_library(rnnoise_modern_delay_probe SHARED
 "${CMAKE_CURRENT_SOURCE_DIR}/../tests/nr3_delay_probe.c" "${RNM}/src/rnn.c" "${RNM}/src/pitch.c"
 "${RNM}/src/kiss_fft.c" "${RNM}/src/celt_lpc.c" "${RNM}/src/nnet.c"
 "${RNM}/src/nnet_default.c" "${RNM}/src/parse_lpcnet_weights.c"
 "${RNM}/src/rnnoise_data.c" "${RNM}/src/rnnoise_tables.c")
target_include_directories(rnnoise_modern_delay_probe PRIVATE "${RNM}/src" "${RNM}/include")
target_compile_definitions(rnnoise_modern_delay_probe PRIVATE WIN32 RNNOISE_BUILD DLL_EXPORT _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS __SSE2__ USE_WEIGHTS_FILE)
set_target_properties(rnnoise_modern_delay_probe PROPERTIES OUTPUT_NAME "rnnoise-modern-delay-probe")
