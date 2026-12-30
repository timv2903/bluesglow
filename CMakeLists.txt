cmake_minimum_required(VERSION 3.15)
project(bluesglow VERSION 13.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Plugin formats to build. CLAP + LV2 are the native choices on Linux,
# VST3 is added for hosts that support nothing else (e.g. Bitwig < 5, Tracktion).
# On Windows CLAP + VST3 cover all common hosts (Reaper, Bitwig, Cubase, Studio One, ...).
if(WIN32)
  set(BLUESGLOW_TARGETS clap vst3 CACHE STRING "DPF targets (clap lv2 vst3 vst2 jack)")
else()
  set(BLUESGLOW_TARGETS clap lv2 vst3 CACHE STRING "DPF targets (clap lv2 vst3 vst2 jack)")
endif()
option(BLUESGLOW_TESTS "Build the offline DSP test" ON)

option(BLUESGLOW_GUI "Build the graphical user interface (needs OpenGL + X11 dev packages on Linux)" ON)

# Windows builds (MinGW-w64, also cross-compiled from Linux): link the C/C++
# runtime statically, so the plugin is a single file without DLL dependencies.
if(MINGW)
  add_link_options(-static -static-libgcc -static-libstdc++)
endif()

# Linux release builds (packaging/build-release.sh): link libstdc++/libgcc
# statically and keep their symbols private, so the plugin neither depends on
# the distribution's libstdc++ version nor clashes with the one of the DAW.
option(BLUESGLOW_STATIC_RUNTIME "Link the C++ runtime statically (Linux release builds)" OFF)
if(BLUESGLOW_STATIC_RUNTIME AND NOT MINGW AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_link_options(-static-libgcc -static-libstdc++ -Wl,--exclude-libs,ALL)
endif()

# Sanitizers of GCC and Clang for the tests, e.g. "address,undefined" or "thread" (tests/sanitize.sh)
set(BLUESGLOW_SANITIZE "" CACHE STRING "Build everything with these sanitizers")
if(BLUESGLOW_SANITIZE)
  add_compile_options(-fsanitize=${BLUESGLOW_SANITIZE} -fno-omit-frame-pointer)
  add_link_options(-fsanitize=${BLUESGLOW_SANITIZE})
  add_compile_definitions(BLUESGLOW_SANITIZED)
  set(BLUESGLOW_OPT -O1)   # -O3 takes the compiler many minutes with sanitizers
else()
  set(BLUESGLOW_OPT -O3)
endif()

# Test coverage with gcov (tests/coverage.sh)
option(BLUESGLOW_COVERAGE "Count which lines the tests reach" OFF)
if(BLUESGLOW_COVERAGE)
  # simple counters: two threads can lose a count, but a line that was reached never shows zero
  add_compile_options(--coverage -fprofile-update=single)
  add_link_options(--coverage)
endif()

# DPF comes as a git submodule. GitHub's "Download ZIP" leaves submodules out,
# so if the folder is empty, fetch the same DPF revision automatically.
set(BLUESGLOW_DPF_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dpf")
if(NOT EXISTS ${BLUESGLOW_DPF_DIR}/CMakeLists.txt)
  message(STATUS "dpf/ is empty (ZIP download?) - fetching DPF from GitHub")
  include(FetchContent)
  FetchContent_Declare(dpf
    GIT_REPOSITORY https://github.com/DISTRHO/DPF.git
    GIT_TAG 4238e1c7f0351bbe488d79f0899c540543ac7583)
  FetchContent_GetProperties(dpf)
  if(NOT dpf_POPULATED)
    FetchContent_Populate(dpf)
  endif()
  set(BLUESGLOW_DPF_DIR "${dpf_SOURCE_DIR}")
  set(BLUESGLOW_DPF_BIN "${dpf_BINARY_DIR}")
endif()

# The GUI needs DPF's own submodule (pugl). Fetch it if DPF was cloned without --recursive.
set(_pugl "${BLUESGLOW_DPF_DIR}/dgl/src/pugl-upstream/include/pugl/pugl.h")
if(BLUESGLOW_GUI AND NOT EXISTS ${_pugl})
  find_package(Git QUIET)
  if(GIT_FOUND AND EXISTS ${BLUESGLOW_DPF_DIR}/.git)
    message(STATUS "Fetching DPF submodule pugl (needed for the GUI)")
    execute_process(COMMAND ${GIT_EXECUTABLE} submodule update --init --recursive
                    WORKING_DIRECTORY ${BLUESGLOW_DPF_DIR})
  endif()
  if(NOT EXISTS ${_pugl} AND GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} clone https://github.com/DISTRHO/pugl.git
                            ${BLUESGLOW_DPF_DIR}/dgl/src/pugl-upstream)
    execute_process(COMMAND ${GIT_EXECUTABLE} checkout 5e2621d714ddf1cb0f86e852f8ba5dffe04aa3a3
                    WORKING_DIRECTORY ${BLUESGLOW_DPF_DIR}/dgl/src/pugl-upstream)
  endif()
endif()

# GUI dependencies: build without GUI (generic host UI) instead of failing
if(BLUESGLOW_GUI)
  # DPF links "${OPENGL_gl_LIBRARY}", which FindOpenGL leaves empty in GLVND mode
  # (the default on current distros) -> force the legacy libGL lookup like DPF does
  if(NOT OpenGL_GL_PREFERENCE)
    set(OpenGL_GL_PREFERENCE "LEGACY")
  endif()
  find_package(OpenGL QUIET)
  if(WIN32 OR APPLE)
    set(X11_FOUND TRUE)   # native windowing, no X11 needed
  else()
    find_package(X11 QUIET)
  endif()
  if(NOT OPENGL_FOUND OR NOT X11_FOUND OR NOT EXISTS ${_pugl})
    message(WARNING
      "Bluesglow: GUI disabled - OpenGL/X11 development files (or pugl) not found.\n"
      "On Debian/Ubuntu install them with:\n"
      "  sudo apt install libgl-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libdbus-1-dev\n"
      "then delete the build folder and run cmake again.")
    set(BLUESGLOW_GUI OFF)
  endif()
endif()

if(BLUESGLOW_DPF_BIN)
  add_subdirectory(${BLUESGLOW_DPF_DIR} ${BLUESGLOW_DPF_BIN})
else()
  add_subdirectory(${BLUESGLOW_DPF_DIR})
endif()

if(BLUESGLOW_GUI)
  message(STATUS "Bluesglow: building with GUI")
  include(cmake/assets.cmake)
  file(GLOB BLUESGLOW_UI_FILES CONFIGURE_DEPENDS plugin/ui/*.cpp)
  file(GLOB BLUESGLOW_GRAPHICS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/plugin/ui/graphics/*.jpg
       ${CMAKE_CURRENT_SOURCE_DIR}/plugin/ui/graphics/*.png ${CMAKE_CURRENT_SOURCE_DIR}/plugin/ui/fonts/*.ttf)
  bluesglow_embed(${CMAKE_CURRENT_BINARY_DIR}/Assets.cpp ${BLUESGLOW_GRAPHICS})
  dpf_add_plugin(bluesglow
    TARGETS ${BLUESGLOW_TARGETS}
    UI_TYPE opengl
    USE_FILE_BROWSER
    MONOLITHIC   # LV2 too: plugin and window in one file, see plugin/InsideLink.hpp
    FILES_DSP plugin/BluesglowPlugin.cpp
    FILES_UI plugin/BluesglowUI.cpp plugin/KeyboardFocus.cpp plugin/Session.cpp ${BLUESGLOW_UI_FILES}
             ${CMAKE_CURRENT_BINARY_DIR}/Assets.cpp)
  target_include_directories(bluesglow-ui PRIVATE ${BLUESGLOW_DPF_DIR}/dgl/src/nanovg)
  # belt and braces: link the GL libraries explicitly, whatever FindOpenGL chose
  if(TARGET OpenGL::GL)
    target_link_libraries(dgl-opengl PRIVATE OpenGL::GL)
  endif()
  if(TARGET OpenGL::GLX)
    target_link_libraries(dgl-opengl PRIVATE OpenGL::GLX)
  endif()
else()
  dpf_add_plugin(bluesglow
    TARGETS ${BLUESGLOW_TARGETS}
    FILES_DSP plugin/BluesglowPlugin.cpp)
  target_compile_definitions(bluesglow PUBLIC BLUESGLOW_NO_UI)
endif()

target_include_directories(bluesglow PUBLIC plugin plugin/ui dsp)
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)   # the helper thread of Dual Amp
target_link_libraries(bluesglow PUBLIC Threads::Threads)
# the version stands only at the top of this file; the packages take it from there too
target_compile_definitions(bluesglow PUBLIC
  BLUESGLOW_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
  BLUESGLOW_VERSION_MINOR=${PROJECT_VERSION_MINOR}
  BLUESGLOW_VERSION_PATCH=${PROJECT_VERSION_PATCH})

# GCC can merge two functions that look alike although they were optimised for different
# value ranges. MinGW GCC 13 did that with TubeDevice<1, 0>::nz and TubeDevice<2, 0>::nz:
# the solver lost sight of the second tube and took up to 20 % more steps. Only saves code size
set(BLUESGLOW_NO_ICF "")
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  set(BLUESGLOW_NO_ICF -fno-ipa-icf)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  # fast but IEEE-safe math; no -ffast-math so NaN/denormal handling stays predictable
  target_compile_options(bluesglow PUBLIC ${BLUESGLOW_OPT} -fno-math-errno ${BLUESGLOW_NO_ICF})
endif()

# the presets in the list of an LV2 host leave the player's setup alone, see cmake/lv2_presets.cpp
if(TARGET bluesglow-lv2)
  add_executable(lv2_presets cmake/lv2_presets.cpp)
  target_include_directories(lv2_presets PRIVATE plugin dsp)
  add_dependencies(bluesglow-lv2 lv2_presets)
  add_custom_command(TARGET bluesglow-lv2 POST_BUILD
    COMMAND lv2_presets ${CMAKE_BINARY_DIR}/bin/bluesglow.lv2/presets.ttl VERBATIM)
  if(BLUESGLOW_GUI)
    # plugin and window in one file. DPF wants to be told; it only warns that the window does not use the plugin
    # directly, which it does not have to
    target_compile_definitions(bluesglow-lv2 PRIVATE DISTRHO_PLUGIN_AND_UI_IN_SINGLE_OBJECT=1)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      target_compile_options(bluesglow-lv2 PRIVATE "$<IF:$<CXX_COMPILER_ID:GNU>,-Wno-cpp,-Wno-#warnings>")
    endif()
    # the two files of the versions up to 12.0, in a build folder that is used again
    set(_old bluesglow_dsp.so bluesglow_dsp.ttl bluesglow_ui.so bluesglow_ui.ttl)
    list(TRANSFORM _old PREPEND ${CMAKE_BINARY_DIR}/bin/bluesglow.lv2/)
    add_custom_command(TARGET bluesglow-lv2 POST_BUILD COMMAND ${CMAKE_COMMAND} -E rm -f ${_old} VERBATIM)
  endif()
endif()

# Clang keeps the sanitizer runtime in the program that loads the plugin (state_test)
if(BLUESGLOW_SANITIZE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND TARGET bluesglow-clap)
  target_link_options(bluesglow-clap PRIVATE -Wl,-z,undefs)
endif()

if(BLUESGLOW_TESTS)
  add_executable(bluesglow_test tests/offline_test.cpp)
  target_include_directories(bluesglow_test PRIVATE dsp plugin)
  target_link_libraries(bluesglow_test PRIVATE Threads::Threads)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # the same optimisation as the plugin: the tests check the code that ships
    target_compile_options(bluesglow_test PRIVATE ${BLUESGLOW_OPT} -fno-math-errno ${BLUESGLOW_NO_ICF} -Wall -Wextra)
  endif()
  enable_testing()
  add_test(NAME dsp COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-tests.sh $<TARGET_FILE:bluesglow_test>)

  # circuit simulation core: tube models, DK solver, SPICE references
  add_executable(circuit_test tests/circuit_test.cpp)
  target_include_directories(circuit_test PRIVATE dsp tests)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(circuit_test PRIVATE ${BLUESGLOW_OPT} -fno-math-errno ${BLUESGLOW_NO_ICF} -Wall -Wextra)
  endif()
  target_link_libraries(circuit_test PRIVATE Threads::Threads)
  add_test(NAME circuit COMMAND circuit_test)

  # sound of all presets against the stored reference, damaged files, random settings, real-time rules, order of the pedals
  add_executable(fingerprint_test tests/fingerprint_test.cpp)
  add_executable(robustness_test tests/robustness_test.cpp)
  add_executable(pedal_order_test tests/pedal_order_test.cpp)
  foreach(_test fingerprint_test robustness_test pedal_order_test)
    target_include_directories(${_test} PRIVATE dsp plugin)
    target_link_libraries(${_test} PRIVATE Threads::Threads)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      target_compile_options(${_test} PRIVATE ${BLUESGLOW_OPT} -fno-math-errno ${BLUESGLOW_NO_ICF} -Wall -Wextra)
    endif()
  endforeach()
  add_test(NAME fingerprint COMMAND fingerprint_test ${CMAKE_CURRENT_SOURCE_DIR}/tests/fingerprint.txt)
  add_test(NAME files COMMAND robustness_test files)
  add_test(NAME settings COMMAND robustness_test settings)
  add_test(NAME threads COMMAND robustness_test threads)
  add_test(NAME realtime COMMAND robustness_test realtime)
  foreach(_part sound any moving)
    add_test(NAME pedal-order-${_part} COMMAND pedal_order_test ${_part})
  endforeach()

  # what the window knows and does, without a window: undo, presets, A/B, cabinet file, INTERFACE
  add_executable(session_test tests/session_test.cpp plugin/Session.cpp)
  target_include_directories(session_test PRIVATE dsp plugin)
  target_link_libraries(session_test PRIVATE Threads::Threads)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(session_test PRIVATE -Wall -Wextra)
  endif()
  add_test(NAME session COMMAND session_test)

  # project state: projects of older versions, saving and loading, damaged states
  if(NOT WIN32 AND "clap" IN_LIST BLUESGLOW_TARGETS)
    add_executable(state_test tests/state_test.cpp)
    target_include_directories(state_test PRIVATE ${BLUESGLOW_DPF_DIR}/distrho/src)
    target_link_libraries(state_test PRIVATE ${CMAKE_DL_LIBS})
    add_dependencies(state_test bluesglow-clap)
    add_test(NAME state COMMAND state_test ${CMAKE_BINARY_DIR}/bin/bluesglow.clap ${CMAKE_CURRENT_SOURCE_DIR}/tests/projects)
  endif()

  # minimal CLAP host that loads the real .clap binary
  add_executable(clap_host_test tests/clap_host_test.cpp)
  target_include_directories(clap_host_test PRIVATE ${BLUESGLOW_DPF_DIR}/distrho/src)
  target_link_libraries(clap_host_test PRIVATE ${CMAKE_DL_LIBS})

  # minimal host that opens the plugin GUI (for automated GUI tests)
  if(BLUESGLOW_GUI AND WIN32 AND "clap" IN_LIST BLUESGLOW_TARGETS)   # packaging/build-release.sh runs it under Wine
    add_executable(clap_gui_test tests/clap_gui_test.cpp)
    target_include_directories(clap_gui_test PRIVATE ${BLUESGLOW_DPF_DIR}/distrho/src)
  elseif(BLUESGLOW_GUI AND NOT APPLE)
    add_executable(clap_gui_test tests/clap_gui_test.cpp)
    target_include_directories(clap_gui_test PRIVATE ${BLUESGLOW_DPF_DIR}/distrho/src)
    target_link_libraries(clap_gui_test PRIVATE X11::X11 ${CMAKE_DL_LIBS})
    find_program(BLUESGLOW_XVFB Xvfb)
    find_program(BLUESGLOW_XDOTOOL xdotool)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(BLUESGLOW_XVFB AND BLUESGLOW_XDOTOOL AND Python3_FOUND)
      add_test(NAME gui COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/gui_test.py
               $<TARGET_FILE:clap_gui_test> ${CMAKE_BINARY_DIR}/bin/bluesglow.clap)
    endif()
  endif()

  # minimal LV2 host (optional, needs liblilv-dev)
  find_package(PkgConfig QUIET)
  if(PKG_CONFIG_FOUND AND NOT WIN32)
    pkg_check_modules(LILV QUIET IMPORTED_TARGET lilv-0)
    if(LILV_FOUND)
      add_executable(lv2_host_test tests/lv2_host_test.cpp)
      target_include_directories(lv2_host_test PRIVATE dsp)
      target_link_libraries(lv2_host_test PRIVATE PkgConfig::LILV)
      if(TARGET bluesglow-lv2)
        add_dependencies(lv2_host_test bluesglow-lv2)
        add_test(NAME lv2-presets COMMAND lv2_host_test --presets)
        set_tests_properties(lv2-presets PROPERTIES ENVIRONMENT "LV2_PATH=${CMAKE_BINARY_DIR}/bin")
      endif()
    endif()
  endif()
endif()

# `cmake --install build` copies the plugins into the per-user plugin folders
# that Reaper, Ardour, Bitwig, Carla & co. scan by default.
if(WIN32)
  # per-user locations of the CLAP and VST3 specifications (no admin rights needed)
  file(TO_CMAKE_PATH "$ENV{LOCALAPPDATA}" _local)
  set(BLUESGLOW_USER_PLUGIN_DIR "${_local}/Programs/Common" CACHE PATH "Base folder for CLAP/VST3")
  install(FILES ${CMAKE_BINARY_DIR}/bin/bluesglow.clap DESTINATION ${BLUESGLOW_USER_PLUGIN_DIR}/CLAP)
  install(DIRECTORY ${CMAKE_BINARY_DIR}/bin/bluesglow.vst3 DESTINATION ${BLUESGLOW_USER_PLUGIN_DIR}/VST3)
else()
  set(BLUESGLOW_USER_PLUGIN_DIR "$ENV{HOME}" CACHE PATH "Base folder for .clap/.lv2/.vst3")
  install(FILES ${CMAKE_BINARY_DIR}/bin/bluesglow.clap DESTINATION ${BLUESGLOW_USER_PLUGIN_DIR}/.clap)
  install(DIRECTORY ${CMAKE_BINARY_DIR}/bin/bluesglow.lv2 DESTINATION ${BLUESGLOW_USER_PLUGIN_DIR}/.lv2)
  install(DIRECTORY ${CMAKE_BINARY_DIR}/bin/bluesglow.vst3 DESTINATION ${BLUESGLOW_USER_PLUGIN_DIR}/.vst3)
endif()
