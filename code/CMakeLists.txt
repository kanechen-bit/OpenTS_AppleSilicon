# Limit the generated solution to supported configurations.
set(CMAKE_CONFIGURATION_TYPES Debug Release CACHE STRING "" FORCE)

#
# ---------------------------------------------------------
# Directories that build as their own project
# ---------------------------------------------------------
#
set(SUBPROJECT_DIRS
    "language"
    "vqalib"
)

#
# ---------------------------------------------------------
# Gather all potential OpenTS files
# ---------------------------------------------------------
#
file(GLOB_RECURSE OPENTS_RAW CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.hh"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.rc"
)

#
# ---------------------------------------------------------
# Remove files that belong to a subproject
# ---------------------------------------------------------
#
set(OPENTS_SRC "")
foreach(f ${OPENTS_RAW})
    set(EXCLUDED FALSE)
    foreach(dir ${SUBPROJECT_DIRS})
        if(f MATCHES "^${CMAKE_CURRENT_SOURCE_DIR}/${dir}/.*")
            set(EXCLUDED TRUE)
        endif()
    endforeach()

    if(NOT EXCLUDED)
        list(APPEND OPENTS_SRC "${f}")
    endif()
endforeach()

# The Win32 shim in port/ builds only for the experimental macOS target.
if(NOT OPENTS_EXPERIMENTAL_NONWIN32)
    list(FILTER OPENTS_SRC EXCLUDE REGEX "^${CMAKE_CURRENT_SOURCE_DIR}/port/")
endif()

#
# ---------------------------------------------------------
# Create actual OpenTS executable (Win32)
# ---------------------------------------------------------
#
message(STATUS "${PROJECT_NAME}: Creating '${PROJECT_NAME}' executable...")

add_executable(OpenTS WIN32 ${OPENTS_SRC})
target_compile_features(OpenTS PRIVATE cxx_std_20)

#
# ---------------------------------------------------------
# Output paths
# ---------------------------------------------------------
#
message(STATUS "${PROJECT_NAME}: Setting binary output paths...")

set_target_properties(OpenTS PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"

    # Built under the shipped names, so the executable, the symbol file the debug record
    # names, and the map reach the run directory without a rename.
    OUTPUT_NAME_DEBUG "GameD"
    OUTPUT_NAME_RELEASE "Game"
    PDB_NAME_DEBUG "GameD"
    PDB_NAME_RELEASE "Game"
)

set_target_properties(OpenTS PROPERTIES
    VS_DEBUGGER_COMMAND "$<TARGET_FILE:OpenTS>"
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:OpenTS>"
    VS_DEBUGGER_COMMAND_ARGUMENTS "-DATADIR=${OPENTS_GAME_DIR}"
)

#
# ---------------------------------------------------------
# Compile flags
# ---------------------------------------------------------
#
message(STATUS "${PROJECT_NAME}: Applying compiler flags...")

if(MSVC)
    set(OPENTS_COMPILE_OPTIONS

    # ================= DEBUG =================
    $<$<CONFIG:Debug>:

        # ---------- C++ ----------
        # /arch:SSE2 -- IEEE-754 single precision, no x87 excess precision.
        # /fp:precise -- no reassociation of the engine's accumulations.
        # /utf-8 -- sources and literals are UTF-8 whatever the build machine's code page.
        $<$<COMPILE_LANGUAGE:CXX>:
            /Zi /Od /RTC1 /GR $<$<CXX_COMPILER_ID:MSVC>:/MP> /EHsc /Oy- /MTd /Zc:__cplusplus /arch:SSE2 /fp:precise /utf-8
        >

        # ---------- C ----------
        $<$<COMPILE_LANGUAGE:C>:
            /Zi /Od /RTC1 $<$<C_COMPILER_ID:MSVC>:/MP> /Oy- /arch:SSE2 /fp:precise /utf-8
        >
    >

    # ================= RELEASE =================
    $<$<CONFIG:Release>:

        # ---------- C++ ----------
        # /arch:SSE2 -- IEEE-754 single precision, no x87 excess precision.
        # /fp:precise -- no reassociation of the engine's accumulations.
        # /utf-8 -- sources and literals are UTF-8 whatever the build machine's code page.
        $<$<COMPILE_LANGUAGE:CXX>:
            /Zi /O2 /GF /GR $<$<CXX_COMPILER_ID:MSVC>:/MP> /EHsc /MT /Zc:__cplusplus /arch:SSE2 /fp:precise /utf-8
        >

        # ---------- C ----------
        $<$<COMPILE_LANGUAGE:C>:
            /Zi /O2 /GF $<$<C_COMPILER_ID:MSVC>:/MP> /arch:SSE2 /fp:precise /utf-8
        >
    >
)

target_compile_options(OpenTS PRIVATE ${OPENTS_COMPILE_OPTIONS})
else()
    # Unsupported non-Windows target. Everything the Win32 compiler gives the
    # engine for free has to be named explicitly here: the MSVC language
    # extensions the headers are written against, and the port shim, which has
    # to be parsed before any engine header so that the declarations two-phase
    # name lookup needs at template-definition time are already visible.
    # Scoped to C++: the shim is C++, and every .c in the tree is a MIDL
    # interface stub excluded from the build, so nothing in C should ever
    # receive it.
    #
    # Held in variables because VQALib needs the identical set: it is linked
    # into this executable, so it has to agree on the shim and on where
    # <windows.h> resolves.
    set(OPENTS_PORT_COMPILE_OPTIONS
        $<$<COMPILE_LANGUAGE:CXX>:-fms-extensions>
        $<$<COMPILE_LANGUAGE:CXX>:-fdeclspec>
        # Matches /fp:precise: a fused multiply-add rounds differently and desyncs a match with Windows.
        -ffp-contract=off
        $<$<COMPILE_LANGUAGE:CXX>:-include${CMAKE_CURRENT_SOURCE_DIR}/port/port_early.h>
    )

    # The shim's own headers, and <windows.h> and friends, resolve through
    # port/shim rather than the system.
    set(OPENTS_PORT_INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/port/shim"
        "${CMAKE_CURRENT_SOURCE_DIR}/port"
    )

    target_compile_options(OpenTS PRIVATE ${OPENTS_PORT_COMPILE_OPTIONS})
    target_include_directories(OpenTS PRIVATE ${OPENTS_PORT_INCLUDE_DIRS})

    # CMAKE_OSX_DEPLOYMENT_TARGET is set in the top-level CMakeLists, before
    # project(), because that is the only place CMake honours it. Setting the
    # MACOSX_DEPLOYMENT_TARGET target property here instead is silently ignored
    # by CMake 4.4: the flag never reaches the build and the binary gets stamped
    # with the host SDK, so a build machine's macOS version becomes the app's
    # minimum. Verified both ways.

    # The shim arrives through -include, so the compiler's dependency scan never
    # records port_early.h or anything it pulls in: editing the shim would rebuild
    # no object at all and leave a silently stale binary. Declare the dependency
    # explicitly so a shim change recompiles every translation unit that parses it.
    set(OPENTS_FORCE_INCLUDED_HEADERS
        "${CMAKE_CURRENT_SOURCE_DIR}/port/port_early.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/port/windows_stub.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/port/com_stub.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/port/port_bridge.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/port/port_gdi.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/port/port_input.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/port/port_resource.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/port/port_windows.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/port/portwindow/port_window.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/port/shim/winuser.h"
    )
    foreach(f ${OPENTS_SRC})
        if(f MATCHES "\\.(cpp|cc|cxx|mm)$")
            set_property(SOURCE "${f}" APPEND PROPERTY OBJECT_DEPENDS ${OPENTS_FORCE_INCLUDED_HEADERS})
        endif()
    endforeach()
endif()

#
# ---------------------------------------------------------
# Subprojects
# ---------------------------------------------------------
#
# The VQA player carries its own project, and hands OpenTS its include path along with the
# library, so the movie code is reached the same way from anywhere in the solution.
add_subdirectory(vqalib)

if(NOT MSVC)
    # The VQA player is linked into this executable, so it has to be built
    # against the same shim the engine is and resolve <windows.h> the same way.
    # Its own project sets these for MSVC only.
    target_compile_options(VQALib PRIVATE ${OPENTS_PORT_COMPILE_OPTIONS})
    target_include_directories(VQALib PRIVATE ${OPENTS_PORT_INCLUDE_DIRS})
endif()

message(STATUS "${PROJECT_NAME}: Adding include paths...")
target_include_directories(OpenTS PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${OPENTS_GENERATED_DIR}"
)

# The generated build stamp has to exist before anything compiles.
add_dependencies(OpenTS OpenTSBuildStamp)

# bgfx's include paths and settings apply only to the two files that include it: the frame
# renderer and the UI overlay renderer.
set(OPENTS_BGFX_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/bgfxbackend.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ui/rml/rmlrender.cpp"
)
set_source_files_properties(${OPENTS_BGFX_SOURCES} PROPERTIES
    INCLUDE_DIRECTORIES
        "${OPENTS_BGFX_DIR}/include;${OPENTS_BX_DIR}/include"
    COMPILE_DEFINITIONS
        "BX_CONFIG_DEBUG=$<IF:$<CONFIG:Debug>,1,$<BOOL:${BX_CONFIG_DEBUG}>>"
    COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:MSVC>:/Zc:preprocessor>"
)

# bx supplies its own <malloc.h> for Apple, which would shadow the system header elsewhere.
if(APPLE)
    set_property(SOURCE ${OPENTS_BGFX_SOURCES} APPEND PROPERTY
        INCLUDE_DIRECTORIES "${OPENTS_BX_DIR}/include/compat/osx"
    )
endif()

# The frame quad's shaders come from the imgui example and the overlay's from the debug
# draw example. The imgui example directory also holds an imgui.h that would shadow Dear
# ImGui's, so only the file that needs those shaders gets that path.
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/bgfxbackend.cpp" APPEND PROPERTY
    INCLUDE_DIRECTORIES "${OPENTS_BGFX_DIR}/examples/common/imgui"
)
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/ui/rml/rmlrender.cpp" APPEND PROPERTY
    INCLUDE_DIRECTORIES "${OPENTS_BGFX_DIR}/examples/common/debugdraw"
)

# bx rewrites __stdcall while its headers are being parsed by clang-cl.  Force the
# compatibility header into the renderer translation units as well as bx/bgfx so the
# MSVC standard-library headers that follow still see the Win32 calling convention.
if(OPENTS_EXPERIMENTAL_CLANG_CL AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    set_property(SOURCE ${OPENTS_BGFX_SOURCES} APPEND PROPERTY
        COMPILE_OPTIONS "/FI${CMAKE_SOURCE_DIR}/thirdparty/bx-clang-compat.h"
    )
endif()

# The texture loader decodes images with the stb_image header from bimg; no other file needs it.
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/ui/rml/rmltexture.cpp" APPEND PROPERTY
    INCLUDE_DIRECTORIES "${OPENTS_BIMG_DIR}/3rdparty/stb"
)

message(STATUS "${PROJECT_NAME}: Adding compilier definitions...")
target_compile_definitions(OpenTS PRIVATE
    NOMINMAX
)

# WIN32 and _WINDOWS are the supported target's own macros. Defining them anywhere else
# would hide the #if !defined(_WIN32) implementations from the compiler and defeat the
# point of configuring an unsupported target.
if(WIN32)
    target_compile_definitions(OpenTS PRIVATE WIN32 _WINDOWS)
endif()

#
# ---------------------------------------------------------
# Windows libraries and linker options
# ---------------------------------------------------------
#
message(STATUS "${PROJECT_NAME}: Applying linker options...")

# Required libraries:
#  Comctl32.lib
#  DbgHelp.lib
#  DSound.lib
#  Version.lib
#  Winmm.lib
#  wsock32.lib
#  + all Win32 libs
#

target_link_libraries(OpenTS PRIVATE
    VQALib

    bgfx
    bx
    bimg
    opents_miniz
    miniaudio
    lzo
    muslmath
    RmlUi::Core
    imgui
    SDL3::SDL3-static
)

# Windows system libraries.
if(WIN32)
    target_link_libraries(OpenTS PRIVATE
        comctl32
        dbghelp
        iphlpapi
        psapi
        version
        winmm
        ws2_32
        kernel32 user32 gdi32 winspool comdlg32 advapi32 shell32
        odbc32 odbccp32
    )
endif()

# The vendored dependencies reach the platform themselves rather than through
# the shim, so on Apple they still need the frameworks they were written
# against. bgfx's Metal backend wants Cocoa, QuartzCore, Metal, IOKit and
# CoreVideo, its Metal video decoder wants CoreMedia and VideoToolbox, and
# miniaudio wants CoreAudio and AudioToolbox.
if(APPLE)
    find_library(COCOA_LIBRARY Cocoa REQUIRED)
    find_library(QUARTZCORE_LIBRARY QuartzCore REQUIRED)
    find_library(METAL_LIBRARY Metal REQUIRED)
    find_library(IOKIT_LIBRARY IOKit REQUIRED)
    find_library(COREVIDEO_LIBRARY CoreVideo REQUIRED)
    find_library(COREMEDIA_LIBRARY CoreMedia REQUIRED)
    find_library(VIDEOTOOLBOX_LIBRARY VideoToolbox REQUIRED)
    find_library(COREAUDIO_LIBRARY CoreAudio REQUIRED)
    find_library(AUDIOTOOLBOX_LIBRARY AudioToolbox REQUIRED)
    find_library(COREFOUNDATION_LIBRARY CoreFoundation REQUIRED)

    # dbgprint.cpp reads the macOS log location from a property list.
    find_package(LibXml2 REQUIRED)
    target_link_libraries(OpenTS PRIVATE LibXml2::LibXml2)

    target_link_libraries(OpenTS PRIVATE
        ${COCOA_LIBRARY} ${QUARTZCORE_LIBRARY} ${METAL_LIBRARY} ${IOKIT_LIBRARY}
        ${COREVIDEO_LIBRARY} ${COREMEDIA_LIBRARY} ${VIDEOTOOLBOX_LIBRARY}
        ${COREAUDIO_LIBRARY} ${AUDIOTOOLBOX_LIBRARY} ${COREFOUNDATION_LIBRARY}
    )
endif()


if(MSVC)
    target_link_options(OpenTS PRIVATE
        /SUBSYSTEM:WINDOWS
        /DEBUG
        /MAP
        # Raises the user address space of a 32-bit process from 2GB to 4GB under 64-bit
        # Windows. Pointers may then have the high bit set, so anything holding one in a
        # signed integer must only round-trip the bits and never compare or scale them. A
        # 64-bit image carries the flag already.
        /LARGEADDRESSAWARE
        # Declares the process per-monitor DPI aware, so a scaled desktop does not blur
        # the frame by stretching the whole window.
        "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/sun.manifest"
        /MANIFEST:EMBED
    )
endif()

#
# ---------------------------------------------------------
# Visual Studio source groups
# ---------------------------------------------------------
#
message(STATUS "${PROJECT_NAME}: Setting up Visual Studio filters...")

# Init Source Files (_*.cpp)
foreach(f ${OPENTS_SRC})
    if(f MATCHES "[/\\\\]_.*\\.cpp$")
        source_group("Source Files\\Init Source Files" FILES ${f})
    endif()
endforeach()

# Init Header Files (_*.h)
foreach(f ${OPENTS_SRC})
    if(f MATCHES "[/\\\\]_.*\\.h$")
        source_group("Header Files\\Init Header Files" FILES ${f})
    endif()
endforeach()

# Define Header Files (*.hh)
foreach(f ${OPENTS_SRC})
    if(f MATCHES "\\.hh$")
        source_group("Header Files\\Define Header Files" FILES ${f})
    endif()
endforeach()

# Resource Files
foreach(f ${OPENTS_SRC})
    if(f MATCHES "\\.(ico|cur|bmp|gif|jpe?g|rc)$")
        source_group("Resource Files" FILES ${f})
    endif()
endforeach()

# The interface headers the locomotors are written against.
source_group("Interface Files" FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/iflyctrl.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/iloco.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/ipiggy.h"
)

# General source files
source_group("Source Files" REGULAR_EXPRESSION ".*\\.(c|cpp)$")
source_group("Header Files" REGULAR_EXPRESSION ".*\\.(h|hpp)$")

#
# ---------------------------------------------------------
# UI files
# ---------------------------------------------------------
#
# The game reads the ui directory from beside the executable. A separate target copies it
# there, so an edited document reaches the output without a relink.
add_custom_target(OpenTSUIFiles ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/ui" "$<TARGET_FILE_DIR:OpenTS>/ui"
    COMMENT "Copying the UI files beside the executable"
    VERBATIM
)
add_dependencies(OpenTS OpenTSUIFiles)

#
# ---------------------------------------------------------
# Visual Studio startup project
# ---------------------------------------------------------
#
set_property(GLOBAL PROPERTY VS_STARTUP_PROJECT OpenTS)

# ---------------------------------------------------------
# Add the .natvis file for Visual Studio debugging
# ---------------------------------------------------------
# /NATVIS: is an MSVC link option, and the file carries no meaning to another
# linker, so the whole block is MSVC's alone.
if(MSVC)
    set(NATVIS_FILE "${CMAKE_CURRENT_SOURCE_DIR}/sun.natvis")
    source_group("Natvis Files" FILES ${NATVIS_FILE})
    target_sources(OpenTS PRIVATE ${NATVIS_FILE})
    target_link_options(OpenTS PRIVATE "/NATVIS:${NATVIS_FILE}")
endif()
