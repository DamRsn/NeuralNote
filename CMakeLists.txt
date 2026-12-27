cmake_minimum_required(VERSION 3.24)
project(NeuralNotePlugin VERSION 2.2.1)

# C++ settings
set(CMAKE_CXX_STANDARD 23)
enable_language(CXX)

# stb_vorbis is C and does not compile as C++.
enable_language(C)

#Compile commands, useful for some IDEs like VS-Code
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)
set(CMAKE_POSITION_INDEPENDENT_CODE TRUE)

#Minimum MacOS target, set globally. Matches muscriptor.cpp's floor.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum OS X deployment version" FORCE)

# One architecture per build (muscriptor.cpp refuses universal): CMAKE_OSX_ARCHITECTURES, or the
# host's when empty.
if (APPLE)
  if (CMAKE_OSX_ARCHITECTURES)
    set(NEURALNOTE_OSX_ARCH ${CMAKE_OSX_ARCHITECTURES})
  else ()
    set(NEURALNOTE_OSX_ARCH ${CMAKE_HOST_SYSTEM_PROCESSOR})
  endif ()
  message(STATUS "Building for macOS ${NEURALNOTE_OSX_ARCH}")
endif ()

option(NEURALNOTE_MUSCRIPTOR_DEBUG "Build muscriptor.cpp in Debug even when the plugin is Debug" OFF)
option(LTO "Enable Link Time Optimization" ON)
option(NEURALNOTE_FETCH_SOUNDFONT "Download the soundfont at configure time if it is missing" ON)
option(NEURALNOTE_ASIO "Enable ASIO devices on Windows (distributing it needs a Steinberg ASIO license agreement)" ON)

option(NEURALNOTE_SYMBOLS "Build Release with debug info, to read crash reports with" ON)

#static linking in Windows
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Release debug info in every target down to ggml, so set before any add_subdirectory. Windows
# writes PDBs beside the binaries, macOS dSYMs below; Linux keeps it in the binaries.
if (NEURALNOTE_SYMBOLS)
  if (NOT WIN32)
    add_compile_options($<$<CONFIG:Release>:-g>)
  else ()
    if (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
      # /Z7 keeps each object's debug info inside it: no compiler PDB to track, and ccache still works.
      add_compile_options($<$<CONFIG:Release>:/Z7>)

      # /DEBUG turns /OPT:REF and /OPT:ICF off unless asked for. /PDBALTPATH records the PDB's file
      # name in the binary, rather than the path it was built at.
      set(nn_release_link_flags "/DEBUG:FULL /OPT:REF /OPT:ICF /PDBALTPATH:%_PDB%")
    else ()
      add_compile_options($<$<CONFIG:Release>:-g> $<$<CONFIG:Release>:-gcodeview>)
      set(nn_release_link_flags
              "-Xlinker /DEBUG:FULL -Xlinker /OPT:REF -Xlinker /OPT:ICF -Xlinker /PDBALTPATH:%_PDB%")
    endif ()

    foreach (kind EXE SHARED MODULE)
      string(APPEND CMAKE_${kind}_LINKER_FLAGS_RELEASE " ${nn_release_link_flags}")
    endforeach ()
  endif ()
endif ()

add_subdirectory(ThirdParty/JUCE)
add_subdirectory(ThirdParty/TinySoundFont)
add_subdirectory(ThirdParty/minimp3)

# The soundfont the synth plays is not committed; Tools/fetch_soundfont.py downloads and
# SHA-256-verifies its two upstream sources and builds it from them. Run here so a fresh
# clone builds in one step.
# Failing at configure time with the script named beats failing at link time with a
# missing BinaryData symbol.
set(NEURALNOTE_SOUNDFONT "${CMAKE_CURRENT_LIST_DIR}/NeuralNote/Assets/SoundFont/NeuralNote_GM.sf3")

if (NEURALNOTE_FETCH_SOUNDFONT AND NOT EXISTS "${NEURALNOTE_SOUNDFONT}")
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  message(STATUS "Fetching the soundfont sources (~55 MB), one time only")
  execute_process(
          COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_LIST_DIR}/Tools/fetch_soundfont.py"
          RESULT_VARIABLE soundfont_result)
  if (NOT soundfont_result EQUAL 0)
    message(FATAL_ERROR "Could not fetch the soundfont. Run Tools/fetch_soundfont.py by hand.")
  endif ()
endif ()

if (NOT EXISTS "${NEURALNOTE_SOUNDFONT}")
  message(FATAL_ERROR
          "Missing ${NEURALNOTE_SOUNDFONT}.\n"
          "Run Tools/fetch_soundfont.py, or configure with -DNEURALNOTE_FETCH_SOUNDFONT=ON.")
endif ()

# ggml, and the choice of the compute device, for every model library. Before them, so that they use
# this one instead of fetching their own: a binary can only hold one ggml. The Metal class has a name
# of its own, as other plugins in the same host may hold a ggml too.
set(GGS_METAL_CLASS NeuralNoteGGMLMetalClass CACHE STRING "Name for ggml's Objective-C class")
add_subdirectory(ThirdParty/ggml-static ggml-static)

# Transcription gives wrong notes on the GPUs of Intel Macs.
if (APPLE AND NEURALNOTE_OSX_ARCH STREQUAL "x86_64" AND GGS_METAL)
  message(FATAL_ERROR "NeuralNote is CPU only on Intel Macs: configure with -DGGS_METAL=OFF.")
endif ()

# muscriptor.cpp pins CMake >=3.24 and forces itself to build as a
# static library (required inside a plugin bundle). BUILD_TESTING=OFF avoids
# pulling its Catch2/nlohmann_json test dependencies into this build.
set(BUILD_TESTING OFF)
add_subdirectory(ThirdParty/muscriptor.cpp/cpp muscriptor)

# dettato.cpp, the second transcription model. Its tools and tests are off when it is not the
# top-level project.
add_subdirectory(ThirdParty/dettato.cpp/cpp dettato)

# muscriptor.cpp and dettato.cpp (and the ggml they share) can't follow a
# single-config generator's global CMAKE_BUILD_TYPE selectively, so force them to
# optimized code regardless of whether the plugin itself is built Debug or Release.
# NEURALNOTE_MUSCRIPTOR_DEBUG opts back into following the plugin's build type.
if (NOT NEURALNOTE_MUSCRIPTOR_DEBUG)
  foreach (muscriptor_target muscriptor_ggml dettato_ggml ggml_static ggs_ggml_cpu ggml ggml-base ggml-cpu ggml-metal pffft)
    if (TARGET ${muscriptor_target})
      if (MSVC)
        target_compile_options(${muscriptor_target} PRIVATE /O2 /DNDEBUG)
      else ()
        target_compile_options(${muscriptor_target} PRIVATE -O3 -DNDEBUG)
      endif ()
    endif ()
  endforeach ()
endif ()

set(BaseTargetName NeuralNote)

# Set COPY_PLUGIN_AFTER_BUILD to TRUE on Mac and to FALSE on Windows due to permission issues.
# Not when building for another architecture: native hosts couldn't load the copied plugins.
if (APPLE AND NEURALNOTE_OSX_ARCH STREQUAL CMAKE_HOST_SYSTEM_PROCESSOR)
  set(COPY_PLUGIN_AFTER_BUILD TRUE)
else ()
  set(COPY_PLUGIN_AFTER_BUILD FALSE)
endif ()

juce_add_plugin("${BaseTargetName}"
        # VERSION ...                               # Set this if the plugin version is different to the project version
        ICON_BIG "${CMAKE_CURRENT_LIST_DIR}/NeuralNote/Assets/Logo/neuralnote-1024.png"
        COMPANY_NAME "Dr. Audio"
        BUNDLE_ID "com.draudio.neuralnote"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD ${COPY_PLUGIN_AFTER_BUILD}
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "Need access to Microphone"
        HARDENED_RUNTIME_ENABLED TRUE
        PLUGIN_MANUFACTURER_CODE DrAu
        PLUGIN_CODE NRNT
        FORMATS AU VST3 Standalone
        # Only acted on for Linux, the one platform JUCE_USE_CURL is set for below.
        NEEDS_CURL TRUE
        PRODUCT_NAME "NeuralNote")

# juce_add_plugin builds AppIcon.icns / icon.ico from ICON_BIG, with one size in the .icns and
# four in the .ico. Replace them with the full size sets in Assets/Logo.
get_target_property(nn_generated_dir ${BaseTargetName} JUCE_GENERATED_SOURCES_DIRECTORY)
if (APPLE)
  configure_file(NeuralNote/Assets/Logo/NeuralNote.icns "${nn_generated_dir}/AppIcon.icns" COPYONLY)
elseif (WIN32)
  configure_file(NeuralNote/Assets/Logo/NeuralNote.ico "${nn_generated_dir}/icon.ico" COPYONLY)
endif ()

juce_generate_juce_header(${BaseTargetName})

# Source files
file(GLOB_RECURSE SOURCES_PLUGIN ${CMAKE_CURRENT_LIST_DIR}/NeuralNote/*.cpp ${CMAKE_CURRENT_LIST_DIR}/Lib/*.cpp)
file(GLOB_RECURSE HEADERS_PLUGIN ${CMAKE_CURRENT_LIST_DIR}/NeuralNote/*.h ${CMAKE_CURRENT_LIST_DIR}/Lib/*.h)

target_sources(${BaseTargetName} PRIVATE ${SOURCES_PLUGIN} ${HEADERS_PLUGIN})

file(GLOB_RECURSE lib_dirs LIST_DIRECTORIES true ${CMAKE_CURRENT_LIST_DIR}/Lib/*)

foreach (dir ${lib_dirs})
  IF (IS_DIRECTORY ${dir})
    target_include_directories(${BaseTargetName} PRIVATE ${dir})
  ELSE ()
    CONTINUE()
  ENDIF ()
endforeach ()

file(GLOB_RECURSE source_dirs LIST_DIRECTORIES true ${CMAKE_CURRENT_LIST_DIR}/NeuralNote/*)

foreach (dir ${source_dirs})
  IF (IS_DIRECTORY ${dir})
    target_include_directories(${BaseTargetName} PRIVATE ${dir})
  ELSE ()
    CONTINUE()
  ENDIF ()
endforeach ()

#Binary data
file(GLOB RESOURCES_FILES ${CMAKE_CURRENT_LIST_DIR}/NeuralNote/Assets/Fonts/*.ttf)

# The soundfont is its own binary-data target: it is ~13 MB against a few hundred KB
# of fonts and images, and keeping it separate means editing an icon does not
# regenerate (and recompile) the soundfont's source file.
juce_add_binary_data(bin_data SOURCES ${RESOURCES_FILES})
# Its own namespace, or its generated BinaryData.h would collide with bin_data's.
juce_add_binary_data(soundfont_data NAMESPACE SoundFontData HEADER_NAME SoundFontData.h
        SOURCES "${NEURALNOTE_SOUNDFONT}")

target_compile_definitions(${BaseTargetName}
        PUBLIC
        JUCE_WEB_BROWSER=0
        # Without curl, JUCE's Linux networking only speaks plain HTTP, and model downloads are HTTPS.
        JUCE_USE_CURL=$<IF:$<PLATFORM_ID:Linux>,1,0>
        JUCE_VST3_CAN_REPLACE_VST2=0
        # MP3 files are read with minimp3, and the other two are never read.
        JUCE_USE_MP3AUDIOFORMAT=0
        JUCE_USE_OPUS=0
        JUCE_USE_WEBP=0)

target_link_libraries(${BaseTargetName}
        PRIVATE
        juce::juce_audio_utils
        juce::juce_cryptography
        juce::juce_dsp
        muscriptor_ggml
        dettato_ggml
        tinysoundfont
        minimp3
        bin_data
        soundfont_data
        PUBLIC
        juce_recommended_config_flags
        juce_recommended_warning_flags)

# Without default.metallib in the bundle, Metal fails to initialise and Auto runs on the CPU.
foreach (format Standalone VST3 AU)
  if (TARGET ${BaseTargetName}_${format})
    ggs_add_metal_library(${BaseTargetName}_${format})
  endif ()
endforeach ()

# Shipped Linux binaries carry their own C++ runtime instead of needing the build machine's.
if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_options(${BaseTargetName} PUBLIC -static-libstdc++ -static-libgcc)

  # The VST3 exports its entry points only, so the host's own libstdc++ or ggml cannot interpose on
  # the copies linked into it. -z defs fails the link on any symbol left to resolve at load time.
  if (TARGET ${BaseTargetName}_VST3)
    set(nn_vst3_exports "${CMAKE_CURRENT_BINARY_DIR}/vst3_exports.map")
    file(WRITE "${nn_vst3_exports}" "{ global: GetPluginFactory; ModuleEntry; ModuleExit; local: *; };\n")
    target_link_options(${BaseTargetName}_VST3 PRIVATE "-Wl,--version-script=${nn_vst3_exports}" -Wl,-z,defs)
  endif ()
endif ()

if (${LTO})
  target_link_libraries(${BaseTargetName} PUBLIC juce_recommended_lto_flags)
  message(STATUS "Link Time Optimization (LTO) enabled")
endif ()

# Writes each format's dSYM beside its bundle, e.g. VST3/NeuralNote.vst3.dSYM. Single-config
# generators only, as the presets use.
if (NEURALNOTE_SYMBOLS AND APPLE AND CMAKE_BUILD_TYPE STREQUAL "Release")
  foreach (format Standalone VST3 AU)
    set(format_target ${BaseTargetName}_${format})

    if (NOT TARGET ${format_target})
      continue()
    endif ()

    set(format_dir "${CMAKE_CURRENT_BINARY_DIR}/${BaseTargetName}_artefacts/${CMAKE_BUILD_TYPE}/${format}")

    # With LTO, the debug info is in the object the linker generates, which it otherwise deletes
    # before dsymutil can read it.
    if (LTO)
      file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/lto")
      target_link_options(${format_target} PRIVATE
              "LINKER:-object_path_lto,${CMAKE_CURRENT_BINARY_DIR}/lto/${format_target}.o")
    endif ()

    add_custom_command(TARGET ${format_target} POST_BUILD
            COMMAND dsymutil "$<TARGET_FILE:${format_target}>"
                    -o "${format_dir}/$<TARGET_BUNDLE_DIR_NAME:${format_target}>.dSYM"
            VERBATIM)
  endforeach ()
endif ()

if (BUILD_UNIT_TESTS)
  add_subdirectory(Tests)
endif ()

if (WIN32 AND NEURALNOTE_ASIO)
  target_compile_definitions(${BaseTargetName} PUBLIC JUCE_ASIO=1)
endif ()
