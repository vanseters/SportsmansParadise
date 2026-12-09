# Sportsman's Paradise 2 - native port (Windows 11 / macOS on Apple Silicon / Linux)
#
# The game's own sources are not part of this repository: they are read from
# your Sportsman's Paradise CD image (Source/ on the disc) and patched at
# configure time by sp2prep. Configure with
#
#   cmake -B build -DSP2_DISC=/path/to/SportsmansParadise.iso
#
# Without SP2_DISC only the engine, platform layer and prep tool are built
# (that is what CI does).
cmake_minimum_required(VERSION 3.20)
project(SportsmansParadise2 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
  set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "" FORCE)
endif()
if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "" FORCE)
endif()

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "Build with Clang (on Windows: clang-cl, e.g. -T ClangCL or -G Ninja -DCMAKE_CXX_COMPILER=clang-cl). "
                      "The 1999 sources rely on Microsoft C++ extensions that only Clang and MSVC accept, and MSVC is not supported.")
endif()

set(SP2_DISC "" CACHE FILEPATH "Sportsman's Paradise CD image (.iso) or a folder with its contents")
option(SP2_HEADLESS "Build the headless test platform instead of SDL2" OFF)
option(SP2_EMBED "Build a plain SportsmansParadise2 executable to put next to the collection's title menu" OFF)

# ---------------------------------------------------------------- warnings / dialect
set(SP2_CXX_FLAGS
  -Wno-microsoft
  -Wno-address-of-temporary
  -Wno-writable-strings
  -Wno-c++11-narrowing
  -Wno-dangling-else
  -Wno-parentheses
  -Wno-switch
  -Wno-unused-value
  -Wno-comment
  -Wno-deprecated-declarations
  -Wno-invalid-offsetof
  -Wno-format
  -Wno-null-conversion
  -Wno-pointer-bool-conversion
  -Wno-undefined-bool-conversion
  -Wno-tautological-compare
  -Wno-logical-op-parentheses
  -Wno-bitwise-op-parentheses
  -Wno-shift-op-parentheses
  -Wno-inconsistent-missing-override
  -Wno-overloaded-virtual
  -Wno-delete-non-abstract-non-virtual-dtor
  -Wno-self-assign
  -Wno-unused-private-field
  -Wno-missing-declarations
  -Wno-int-to-pointer-cast
  -Wno-ignored-attributes
  -Wno-unknown-pragmas
  -Wno-string-plus-int
  -Wno-implicit-const-int-float-conversion
  -Wno-constant-conversion
  -Wno-macro-redefined
  -Wno-return-type
  -Wno-uninitialized
  -Wno-sometimes-uninitialized
  -Wno-unused-variable
  -Wno-unused-function
  -Wno-unused-but-set-variable
  -Wno-missing-braces
  -Wno-implicit-int-float-conversion
  -Wno-empty-body
  -Wno-sizeof-pointer-memaccess
  -Wno-c++17-extensions
  -Wno-dynamic-class-memaccess
  -Wno-nontrivial-memaccess
  -Wno-reorder-ctor
  -Wno-unused-label
  -Wno-int-conversion
  -Wno-array-bounds
  -Wno-unsequenced
  -Wno-tautological-constant-out-of-range-compare
  -Wno-undefined-inline
  -Wno-delete-incomplete
  -ferror-limit=200
)
if(MSVC)  # clang-cl
  list(APPEND SP2_CXX_FLAGS /EHsc /bigobj -Wno-microsoft-goto -Wno-microsoft-template)
  list(TRANSFORM SP2_CXX_FLAGS REPLACE "^-ferror-limit=.*" "/clang:-ferror-limit=200")
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS NOMINMAX)
else()
  list(APPEND SP2_CXX_FLAGS -fms-extensions)
endif()

# ---------------------------------------------------------------- SDL2
if(NOT SP2_HEADLESS)
  find_package(SDL2 CONFIG QUIET)
  if(NOT SDL2_FOUND)
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL2 URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz)
    FetchContent_MakeAvailable(SDL2)
  endif()
  if(TARGET SDL2::SDL2-static)
    set(SP2_SDL SDL2::SDL2-static)
  else()
    set(SP2_SDL SDL2::SDL2)
  endif()
endif()

# ---------------------------------------------------------------- disc reader and platform
# These see the real system headers, so they do not get the compat include path.
add_library(sp2vfs STATIC compat/vfs.cpp)
if(SP2_HEADLESS)
  add_library(sp2platform STATIC platform/platform_null.cpp)
else()
  add_library(sp2platform STATIC platform/platform_sdl.cpp)
  target_compile_definitions(sp2platform PRIVATE SDL_MAIN_HANDLED)
  target_link_libraries(sp2platform PUBLIC ${SP2_SDL})
  if(WIN32)
    target_link_libraries(sp2platform PUBLIC comdlg32)
  endif()
endif()
target_include_directories(sp2platform PUBLIC platform)
find_package(Threads REQUIRED)
target_link_libraries(sp2platform PUBLIC Threads::Threads)

# ---------------------------------------------------------------- prep tool and game sources
set(SP2_PREP_BUILD ${CMAKE_BINARY_DIR}/_sp2prep)
set(SP2_SRC ${CMAKE_BINARY_DIR}/sp2src)
set(SP2_HAVE_GAME OFF)
if(SP2_DISC)
  if(NOT EXISTS "${SP2_DISC}")
    message(FATAL_ERROR "SP2_DISC: ${SP2_DISC} does not exist")
  endif()
  file(GLOB SP2_PATCHES ${CMAKE_SOURCE_DIR}/patches/*/*.diff)
  set(_stamp ${SP2_SRC}/prep.stamp)
  set(_need_prep ON)
  if(EXISTS ${_stamp})
    set(_need_prep OFF)
    foreach(p ${SP2_PATCHES} ${CMAKE_SOURCE_DIR}/tools/prep/sp2prep.cpp)
      if(${p} IS_NEWER_THAN ${_stamp})
        set(_need_prep ON)
      endif()
    endforeach()
  endif()
  if(_need_prep)
    message(STATUS "Building sp2prep")
    execute_process(COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR}/tools/prep -B ${SP2_PREP_BUILD}
                            -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
                    RESULT_VARIABLE r)
    if(r)
      message(FATAL_ERROR "configuring sp2prep failed")
    endif()
    execute_process(COMMAND ${CMAKE_COMMAND} --build ${SP2_PREP_BUILD} --config Release RESULT_VARIABLE r)
    if(r)
      message(FATAL_ERROR "building sp2prep failed")
    endif()
    find_program(SP2PREP sp2prep PATHS ${SP2_PREP_BUILD} ${SP2_PREP_BUILD}/Release NO_DEFAULT_PATH NO_CACHE)
    message(STATUS "Extracting and patching the game sources from ${SP2_DISC}")
    file(REMOVE_RECURSE ${SP2_SRC})
    execute_process(COMMAND ${SP2PREP} ${SP2_DISC} ${CMAKE_SOURCE_DIR}/patches ${SP2_SRC} RESULT_VARIABLE r)
    if(r)
      message(FATAL_ERROR "sp2prep failed")
    endif()
  endif()
  set(SP2_HAVE_GAME ON)
endif()

# ---------------------------------------------------------------- engine + game
set(SP2_ENGINE_SOURCES
  engine/src/assets3d.cpp engine/src/drivers.cpp engine/src/graphics.cpp engine/src/input.cpp
  engine/src/map.cpp engine/src/misc.cpp engine/src/parser.cpp engine/src/parser_collide.cpp
  engine/src/parser_render.cpp engine/src/raster.cpp engine/src/resource.cpp engine/src/softd3d.cpp
  engine/src/sound.cpp engine/src/sprite.cpp engine/src/ssm.cpp engine/src/ui.cpp
  compat/gdi.cpp compat/mfc_core.cpp compat/mfc_wnd.cpp compat/main.cpp)

set(SP2_GAME_NAMES
  CInvalidBitDepthDialog.cpp
  ConfigData.cpp
  MainFrm.cpp
  SActor.cpp
  SActorManager.cpp
  SAnimal.cpp
  SAnimalFactory.cpp
  SAnimalIndicators.cpp
  SAnimalInfo.cpp
  SAppState.cpp
  SButtonText.cpp
  SCommandDialog.cpp
  SCommandHist.cpp
  SCommandLine.cpp
  SCommandWnd.cpp
  SCursor.cpp
  SCursorMonitor.cpp
  SDecal.cpp
  SGPS.cpp
  SGPSModel.cpp
  SGameBagDialog.cpp
  SGameMsg.cpp
  SGamePauseAppState.cpp
  SGameRunAppState.cpp
  SGameScreen.cpp
  SGameServer.cpp
  SGameSetupAppState.cpp
  SGraphics.cpp
  SGraphics2.cpp
  SHunterInfo.cpp
  SInput.cpp
  SInteractiveActor.cpp
  SIntroAppState.cpp
  SInvMap.cpp
  SInventoryDialog.cpp
  SItem.cpp
  SItemDefs.cpp
  SLoadingDialog.cpp
  SMapModel.cpp
  SMenuChooseEquipment.cpp
  SMenuChooseHunter.cpp
  SMenuChooseLocation.cpp
  SMenuChooseWeapon.cpp
  SMenuGameCredits.cpp
  SMenuHowToPlay.cpp
  SMenuLogBook.cpp
  SMenuMain.cpp
  SMenuSecond.cpp
  SMsgHandler.cpp
  SPlayer.cpp
  SPlayerData.cpp
  SProjectile.cpp
  SProjectileDefs.cpp
  SScreenHuntView.cpp
  SScreenManager.cpp
  SScreenPrairieDogFarmView.cpp
  SScreenTargetRange.cpp
  SSkeet.cpp
  SSkeetChunk.cpp
  SSkeetLauncher.cpp
  SSmoke.cpp
  SSoundObj.cpp
  SSurfaceDC.cpp
  STarget.cpp
  SViewModel.cpp
  SWeapon.cpp
  SWeaponDefs.cpp
  SWeather.cpp
  SWeatherElement.cpp
  SWeatherRain.cpp
  SWeatherSnow.cpp
  StdAfx.cpp
  TH2.cpp
  sdxDriverDialog.cpp
  smound.cpp
)

if(SP2_HAVE_GAME)
  list(TRANSFORM SP2_GAME_NAMES PREPEND ${SP2_SRC}/game/ OUTPUT_VARIABLE SP2_GAME_SOURCES)
  set(SP2_ALL ${SP2_ENGINE_SOURCES} ${SP2_GAME_SOURCES} ${SP2_SRC}/strings.cpp)
  if(SP2_EMBED)
    if(WIN32)
      add_executable(sp2 WIN32 ${SP2_ALL} packaging/windows/sp2.rc)
      target_link_options(sp2 PRIVATE /ENTRY:mainCRTStartup)
    else()
      add_executable(sp2 ${SP2_ALL})
    endif()
    set_target_properties(sp2 PROPERTIES OUTPUT_NAME "SportsmansParadise2")
  elseif(APPLE)
    add_executable(sp2 MACOSX_BUNDLE ${SP2_ALL})
    set_target_properties(sp2 PROPERTIES
      OUTPUT_NAME "Sportsman's Paradise 2"
      MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist.in
      MACOSX_BUNDLE_GUI_IDENTIFIER org.sp2port.sportsmansparadise2
      MACOSX_BUNDLE_BUNDLE_NAME "Sportsman's Paradise 2"
      MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION})
  elseif(WIN32)
    add_executable(sp2 WIN32 ${SP2_ALL} packaging/windows/sp2.rc)
    set_target_properties(sp2 PROPERTIES OUTPUT_NAME "SportsmansParadise2")
    target_link_options(sp2 PRIVATE /ENTRY:mainCRTStartup)
  else()
    add_executable(sp2 ${SP2_ALL})
    set_target_properties(sp2 PROPERTIES OUTPUT_NAME "sportsmans-paradise-2")
  endif()
  set(SP2_TARGET sp2)
else()
  # No disc: the engine needs the disc's headers, so only the parts that do
  # not (MFC/Win32 layer, software Direct3D device) are built, plus a test.
  add_library(sp2core STATIC compat/gdi.cpp compat/mfc_core.cpp compat/mfc_wnd.cpp engine/src/softd3d.cpp)
  set(SP2_TARGET sp2core)
  add_executable(softd3d_test tests/softd3d_test.cpp)
  target_compile_options(softd3d_test PRIVATE ${SP2_CXX_FLAGS})
  target_include_directories(softd3d_test PRIVATE compat engine/src platform)
  target_link_libraries(softd3d_test PRIVATE sp2core sp2platform sp2vfs)
  enable_testing()
  add_test(NAME softd3d COMMAND softd3d_test)
endif()

target_compile_options(${SP2_TARGET} PRIVATE ${SP2_CXX_FLAGS})
target_include_directories(${SP2_TARGET} PRIVATE compat)
if(SP2_HAVE_GAME)
  target_include_directories(${SP2_TARGET} PRIVATE ${SP2_SRC}/engine/include ${SP2_SRC}/game)
endif()
target_include_directories(${SP2_TARGET} PRIVATE engine/src platform)
target_link_libraries(${SP2_TARGET} PRIVATE sp2platform sp2vfs)
