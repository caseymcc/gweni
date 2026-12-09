# CMake build instructions for gweni

# configure cmake
# 3.16: policy CMP0077 NEW, so a project taking gweni with add_subdirectory can
# set gweni's options with a plain set() before it (GitHub issue #702)
cmake_minimum_required(VERSION 3.16)

set(CMAKE_CXX_STANDARD 17)

if(WIN32)
    add_definitions(-DNOMINMAX)
endif()

# Dependencies are provided by vcpkg (see vcpkg.json). The vcpkg toolchain file
# is supplied via CMAKE_TOOLCHAIN_FILE by generate.sh; all builds run inside the
# Docker container (see run_docker.sh).
cmake_policy(SET CMP0074 NEW)

# GL through glvnd (libOpenGL, libGLX, libEGL), not the legacy libGL, whatever
# toolchain configures this tree: generate.sh's chainloaded
# cmake/linux_toolchain.cmake says the same, and a vcpkg port's configure must
# agree with it. The installed gweniConfig.cmake sets it before finding OpenGL.
if(NOT DEFINED OpenGL_GL_PREFERENCE)
    set(OpenGL_GL_PREFERENCE GLVND)
endif()

option(GWENI_RENDER_OPENGL_CORE "Opengl 3.0+ Renderer" ON)
# OpenGLCore, the examples, the tests and the bench against <GLES3/gl3.h> and
# libGLESv2 instead of glew, on a GLES 3.0 context (./generate.sh linux gles):
# a call newer than GLES 3.0 does not compile. Emscripten is GLES without it.
option(GWENI_GL_ES "Build the GL renderer against GLES 3.0 instead of desktop GL" OFF)
# Off by default, so a build without the Vulkan headers and tools works;
# ./generate.sh turns it on in every tree it configures (with the vcpkg
# manifest feature "vulkan").
option(GWENI_RENDER_VULKAN "Vulkan 1.3 Renderer" OFF)
# The examples and the tests are gweni's own: a project taking gweni with
# add_subdirectory builds the library alone unless it asks for them. Before
# project(), so CMAKE_SOURCE_DIR against this directory says which it is.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(GWENI_TOP_LEVEL ON)
else()
    set(GWENI_TOP_LEVEL OFF)
endif()
option(GWENI_BUILD_EXAMPLES "Build Examples" ${GWENI_TOP_LEVEL})
option(GWENI_BUILD_TESTS "Build tests" ${GWENI_TOP_LEVEL})
option(GWENI_DEBUG_LOGGING "Verbose per-control update/layout debug logging" OFF)
set(GWENI_SANITIZE "" CACHE STRING "Sanitizers to build with, e.g. address")
option(GWENI_FRAME_POINTERS "Keep frame pointers (-fno-omit-frame-pointer), for profiling" OFF)
# The Python module gweni (python/), on in the desktop Linux trees ./generate.sh
# configures; Python_EXECUTABLE names the interpreter (generate.sh passes it)
option(GWENI_BUILD_PYTHON "Build the Python module gweni" OFF)

project(gweni VERSION 0.1.0 LANGUAGES CXX)

set(GWENI_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
set(GWENI_HEADER_FOLDER "Headers")
set(GWENI_SOURCE_FOLDER "Source")

# The examples/tests use a separately staged CJK font. A library-only
# consumer does not download example resources merely by adding gweni.
if((GWENI_BUILD_EXAMPLES OR GWENI_BUILD_TESTS) AND
        (GWENI_RENDER_OPENGL_CORE OR GWENI_RENDER_VULKAN))
    include(${GWENI_SOURCE_DIR}/cmake/LazyFont.cmake)
endif()

# some build options
set(CMAKE_FIND_FRAMEWORK LAST)
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${GWENI_SOURCE_DIR}/cmake/Modules/")
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# output directory
#set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${GWENI_SOURCE_DIR}/bin) # exe
#set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${GWENI_SOURCE_DIR}/bin) # .dylib
#set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${GWENI_SOURCE_DIR}/lib) # .a
#make_directory(${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
#make_directory(${CMAKE_LIBRARY_OUTPUT_DIRECTORY})

# configure projects
include(${GWENI_SOURCE_DIR}/cmake/Config.cmake)
include(${GWENI_SOURCE_DIR}/cmake/Warnings.cmake)

# write the version info: <gweni/version.h>, in the build tree (configuring
# writes nothing under the source tree), on gweni's include path and installed
set(GWENI_GENERATED_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated/include)
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/gweni_config.h.in
    ${GWENI_GENERATED_INCLUDE_DIR}/gweni/version.h
    @ONLY)

# Sanitizers apply to everything built here, so set them before deps: the
# vendored freetype-gl and imglib must be instrumented too (text_buffer_add_text
# is where an over-read of a gweni string executes). vcpkg's prebuilt
# dependencies stay uninstrumented.
if(GWENI_SANITIZE)
    add_compile_options(-fsanitize=${GWENI_SANITIZE} -fno-omit-frame-pointer)
    add_link_options(-fsanitize=${GWENI_SANITIZE})
endif()

# The profile tree (./generate.sh linux profile) keeps frame pointers so a
# profiler can walk the stack. Set here, before deps, for the same reason as the
# sanitizers: the vendored freetype-gl and imglib are on the hot paths too.
if(GWENI_FRAME_POINTERS)
    add_compile_options(-fno-omit-frame-pointer)
endif()

# The Python module (GWENI_BUILD_PYTHON, python/) links gweni, gweni_app and
# the vendored freetype-gl and imglib into a shared object, so they are built
# position-independent: set before deps, like the sanitizers. Every symbol of
# the module but PyInit__gweni is local (python/exports.map), so nothing in it
# can be interposed. Hidden visibility says so to the compiler: a hidden
# function binds locally, so GCC inlines, clones and calls it directly as under
# the executables' -fPIE (-fno-semantic-interposition alone still left
# Base::visible() and setBounds() out of line, the bench's build construct
# 1.65 % up), and GWENI_HIDDEN_SYMBOLS makes GWENI_EXPORT declare hidden too
# (export.h), so a class's static data is read without the GOT. gweni is static
# in every tree, so nothing outside a DSO needs these symbols; what an
# executable must export (bench/fixedRandom.cpp's getrandom) says so itself.
if(GWENI_BUILD_PYTHON)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    set(CMAKE_C_VISIBILITY_PRESET hidden)
    set(CMAKE_CXX_VISIBILITY_PRESET hidden)
    set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
    add_compile_definitions(GWENI_HIDDEN_SYMBOLS)
    add_compile_options($<$<COMPILE_LANG_AND_ID:CXX,GNU>:-fno-semantic-interposition>
        $<$<COMPILE_LANG_AND_ID:C,GNU>:-fno-semantic-interposition>)
endif()

# The web tree: C++ exceptions as natively. Emscripten builds with catching
# off by default, so a throw (std::filesystem's, say) aborts the page.
# -fexceptions is Emscripten's JavaScript-based exception handling, the one
# that links with the vcpkg ports as they are built (their C setjmp/longjmp,
# libpng's and FreeType's, is Emscripten's JavaScript one, which native wasm
# exceptions, -fwasm-exceptions, refuse to link with). Set before deps, like the
# sanitizers, so everything built here agrees.
if(EMSCRIPTEN)
    add_compile_options(-fexceptions)
    add_link_options(-fexceptions)
    # The release web tree is the hosted site (tools/build_site.sh), which is
    # sent over the network on every visit: -Oz, not CMake's -O3. Measured on
    # ControlTest.wasm: 2566 kB (975 kB gzip) against 3041 kB (1080 kB gzip),
    # with no difference in run time that a browser run shows (its
    # --check-teardown and the resize scenario within 3 %). CMake puts these on
    # the link line too, where emcc runs wasm-opt at the same level.
    set(CMAKE_C_FLAGS_RELEASE "-Oz -DNDEBUG")
    set(CMAKE_CXX_FLAGS_RELEASE "-Oz -DNDEBUG")
endif()

# add our projects
#add_subdirectory(docs)
add_subdirectory(deps)

#gweni library
include_directories(
    ${GWENI_RENDER_INCLUDES}
    ${GWENI_REFLECT_INCLUDE}
)

set(GWENI_UTILS_SOURCE
    include/gweni/utils/json.h
)

set(GWENI_SOURCES
    include/gweni/align.h
    include/gweni/anim.h
    source/anim.cpp
    include/gweni/config.h
    include/gweni/controlList.h
    source/controlList.cpp
    include/gweni/controls.h
    include/gweni/curve.h
    source/curve.cpp
    include/gweni/dragAndDrop.h
    source/dragAndDrop.cpp
    include/gweni/events.h
    source/events.cpp
    include/gweni/export.h
    include/gweni/gradient.h
    source/gradient.cpp
    include/gweni/gweni.h
    source/gweni.cpp
    include/gweni/hook.h
    source/hook.cpp
    include/gweni/inputHandler.h
    source/inputHandler.cpp
    include/gweni/keyBinding.h
    source/keyBinding.cpp
    include/gweni/utils/json.h
    include/gweni/objectIdBank.h
    include/gweni/imageHandle.h
    source/imageHandle.cpp
    include/gweni/postQueue.h
    source/postQueue.cpp
    include/gweni/primitiveIds.h
    source/primitiveIds.cpp
    include/gweni/skin.h
    source/skin.cpp
    include/gweni/text/cells.h
    source/text/cells.cpp
    source/text/cellWidthTable.inc
    include/gweni/text/cellWrap.h
    source/text/cellWrap.cpp
    include/gweni/terminal/emulator.h
    source/terminal/emulator.cpp
    include/gweni/terminal/parser.h
    source/terminal/parser.cpp
    include/gweni/terminal/screen.h
    include/gweni/terminal/types.h
    include/gweni/terminal/input.h
    source/terminal/input.cpp
    source/terminal/screen.cpp
    include/gweni/text/document.h
    source/text/document.cpp
    include/gweni/text/fuzzyMatch.h
    source/text/fuzzyMatch.cpp
    include/gweni/text/highlightCache.h
    source/text/highlightCache.cpp
    include/gweni/text/markdown.h
    source/text/markdown.cpp
    source/text/highlight/languages.h
    source/text/highlight/languages.cpp
    source/text/highlight/scan.h
    source/text/highlight/bash.cpp
    source/text/highlight/diff.cpp
    source/text/highlight/jinja.cpp
    source/text/highlight/json.cpp
    source/text/highlight/markdown.cpp
    source/text/highlight/yaml.cpp
    include/gweni/text/tokenizer.h
    source/text/tokenizer.cpp
    include/gweni/text/richLayout.h
    source/text/richLayout.cpp
    include/gweni/text/selectionModel.h
    source/text/selectionModel.cpp
    include/gweni/text/undoStack.h
    source/text/undoStack.cpp
    include/gweni/text/wrap.h
    source/text/wrap.cpp
    include/gweni/uiTypes.h
    include/gweni/userData.h
    include/gweni/utility.h
    source/utility.cpp
)

set(GWENI_TOOL_SOURCES
    include/gweni/tools/inspector.h
    source/tools/inspector.cpp
    include/gweni/tools/themeEditor.h
    source/tools/themeEditor.cpp
    include/gweni/tools/statsOverlay.h
    source/tools/statsOverlay.cpp
    include/gweni/tools/toolSupport.h
    source/tools/toolSupport.cpp
)

set(GWENI_CONTROL_SOURCES
    include/gweni/controls/base.h
    source/controls/base.cpp
    include/gweni/controls/board.h
    source/controls/board.cpp
    include/gweni/controls/boardColumn.h
    source/controls/boardColumn.cpp
    include/gweni/controls/button.h
    source/controls/button.cpp
    include/gweni/controls/breadcrumb.h
    source/controls/breadcrumb.cpp
    include/gweni/controls/calendar.h
    source/controls/calendar.cpp
    include/gweni/controls/canvas.h
    source/controls/canvas.cpp
    include/gweni/controls/caretBlink.h
    source/controls/caretBlink.cpp
    include/gweni/controls/chart.h
    source/controls/chart.cpp
    include/gweni/controls/chartAxis.h
    source/controls/chartAxis.cpp
    include/gweni/controls/accordion.h
    source/controls/accordion.cpp
    include/gweni/controls/badge.h
    source/controls/badge.cpp
    include/gweni/controls/checkBox.h
    source/controls/checkBox.cpp
    include/gweni/controls/chip.h
    source/controls/chip.cpp
    include/gweni/controls/codeEditor.h
    source/controls/codeEditor.cpp
    include/gweni/controls/codeView.h
    source/controls/codeView.cpp
    include/gweni/controls/collapsibleCategory.h
    source/controls/collapsibleCategory.cpp
    include/gweni/controls/collapsiblePanel.h
    source/controls/collapsiblePanel.cpp
    include/gweni/controls/collapsibleList.h
    include/gweni/controls/colorButton.h
    source/controls/colorButton.cpp
    include/gweni/controls/curveEditor.h
    source/controls/curveEditor.cpp
    include/gweni/controls/dragNumber.h
    source/controls/dragNumber.cpp
    include/gweni/controls/propertySlider.h
    source/controls/propertySlider.cpp
    include/gweni/controls/gradientEditor.h
    source/controls/gradientEditor.cpp
    include/gweni/controls/vectorField.h
    source/controls/vectorField.cpp
    include/gweni/controls/transformEditor.h
    source/controls/transformEditor.cpp
    include/gweni/controls/valueEditor.h
    source/controls/valueEditor.cpp
    include/gweni/controls/colorControls.h
    source/controls/colorControls.cpp
    include/gweni/controls/colorEdit.h
    source/controls/colorEdit.cpp
    include/gweni/controls/colorPicker.h
    source/controls/colorPicker.cpp
    include/gweni/controls/comboBox.h
    source/controls/comboBox.cpp
    include/gweni/controls/crossSplitter.h
    source/controls/crossSplitter.cpp
    include/gweni/controls/dataTable.h
    source/controls/dataTable.cpp
    include/gweni/controls/dateEdit.h
    source/controls/dateEdit.cpp
    include/gweni/controls/filePathEditor.h
    source/controls/filePathEditor.cpp
    include/gweni/controls/treeTable.h
    source/controls/treeTable.cpp
    include/gweni/controls/dockLayout.h
    source/controls/dockLayout.cpp
    include/gweni/controls/dockSpace.h
    source/controls/dockSpace.cpp
    include/gweni/controls/dragger.h
    source/controls/dragger.cpp
    include/gweni/controls/dropDownButton.h
    source/controls/dropDownButton.cpp
    include/gweni/controls/groupBox.h
    source/controls/groupBox.cpp
    include/gweni/controls/heightIndex.h
    source/controls/heightIndex.cpp
    include/gweni/controls/hexView.h
    source/controls/hexView.cpp
    include/gweni/controls/highlight.h
    include/gweni/controls/hsvColorPicker.h
    source/controls/hsvColorPicker.cpp
    include/gweni/controls/horizontalScrollBar.h
    source/controls/horizontalScrollBar.cpp
    include/gweni/controls/horizontalSlider.h
    source/controls/horizontalSlider.cpp
    include/gweni/controls/imagePanel.h
    source/controls/imagePanel.cpp
    include/gweni/controls/itemSelection.h
    source/controls/itemSelection.cpp
    include/gweni/controls/keyBindingEditor.h
    source/controls/keyBindingEditor.cpp
    include/gweni/controls/knob.h
    source/controls/knob.cpp
    include/gweni/controls/label.h
    source/controls/label.cpp
    include/gweni/controls/bullet.h
    source/controls/bullet.cpp
    include/gweni/controls/laneView.h
    source/controls/sequencer.cpp
    include/gweni/controls/sequencer.h
    source/controls/laneView.cpp
    include/gweni/controls/lazyPage.h
    source/controls/lazyPage.cpp
    include/gweni/controls/labelClickable.h
    source/controls/labelClickable.cpp
    include/gweni/controls/toolTip.h
    source/controls/toolTip.cpp
    include/gweni/controls/listBox.h
    source/controls/listBox.cpp
    include/gweni/controls/logView.h
    source/controls/logView.cpp
    include/gweni/controls/markdownDocument.h
    source/controls/markdownDocument.cpp
    include/gweni/controls/markdownView.h
    source/controls/markdownView.cpp
    include/gweni/controls/menu.h
    source/controls/menu.cpp
    include/gweni/controls/menuItem.h
    source/controls/menuItem.cpp
    include/gweni/controls/menuStrip.h
    source/controls/menuStrip.cpp
    include/gweni/controls/navigationRail.h
    source/controls/navigationRail.cpp
    include/gweni/controls/nodeGraph.h
    source/controls/nodeGraph.cpp
    include/gweni/controls/numericUpDown.h
    source/controls/numericUpDown.cpp
    include/gweni/controls/pageControl.h
    source/controls/pageControl.cpp
    include/gweni/controls/plotBase.h
    source/controls/plotBase.cpp
    include/gweni/controls/plotHistogram.h
    source/controls/plotHistogram.cpp
    include/gweni/controls/plotLines.h
    source/controls/plotLines.cpp
    include/gweni/controls/modalScrim.h
    source/controls/modalScrim.cpp
    include/gweni/controls/multiStateButton.h
    source/controls/multiStateButton.cpp
    include/gweni/controls/popup.h
    include/gweni/controls/toast.h
    source/controls/popup.cpp
    include/gweni/controls/overlayPanel.h
    include/gweni/controls/drawer.h
    source/controls/overlayPanel.cpp
    source/controls/drawer.cpp
    source/controls/toast.cpp
    source/controls/touchGesture.h
    source/controls/touchGesture.cpp
    include/gweni/controls/progressBar.h
    source/controls/progressBar.cpp
    include/gweni/controls/properties.h
    source/controls/properties.cpp
    include/gweni/controls/propertyEditors.h
    source/controls/propertyEditors.cpp
    include/gweni/controls/propertyGrid.h
    source/controls/propertyGrid.cpp
    include/gweni/controls/propertyTree.h
    source/controls/propertyTree.cpp
    include/gweni/controls/radioButton.h
    source/controls/radioButton.cpp
    include/gweni/controls/radioButtonController.h
    source/controls/radioButtonController.cpp
    include/gweni/controls/rangeSlider.h
    source/controls/rangeSlider.cpp
    include/gweni/controls/rectangle.h
    source/controls/rectangle.cpp
    include/gweni/controls/resizableControl.h
    source/controls/resizableControl.cpp
    include/gweni/controls/resizer.h
    source/controls/resizer.cpp
    include/gweni/controls/richText.h
    source/controls/richText.cpp
    include/gweni/controls/scrollBar.h
    source/controls/scrollBar.cpp
    include/gweni/controls/scrollBarBar.h
    source/controls/scrollBarBar.cpp
    include/gweni/controls/scrollBarButton.h
    source/controls/scrollBarButton.cpp
    include/gweni/controls/scrollControl.h
    source/controls/scrollControl.cpp
    include/gweni/controls/reorderable.h
    include/gweni/controls/commandPalette.h
    source/controls/commandPalette.cpp
    include/gweni/controls/filteredList.h
    source/controls/filteredList.cpp
    include/gweni/controls/searchComboBox.h
    source/controls/searchComboBox.cpp
    include/gweni/controls/sectionedEdit.h
    source/controls/sectionedEdit.cpp
    include/gweni/controls/selectable.h
    source/controls/reorderable.cpp
    source/controls/selectable.cpp
    include/gweni/controls/segmentedButtons.h
    source/controls/segmentedButtons.cpp
    include/gweni/controls/stepper.h
    source/controls/stepper.cpp
    include/gweni/controls/separator.h
    source/controls/separator.cpp
    include/gweni/controls/slider.h
    source/controls/slider.cpp
    include/gweni/controls/spinner.h
    source/controls/spinner.cpp
    include/gweni/controls/splitButton.h
    source/controls/splitButton.cpp
    include/gweni/controls/splitContainer.h
    source/controls/splitContainer.cpp
    include/gweni/controls/splitterBar.h
    source/controls/splitterBar.cpp
    include/gweni/controls/statusBar.h
    include/gweni/controls/switch.h
    source/controls/switch.cpp
    include/gweni/controls/tabButton.h
    source/controls/tabButton.cpp
    include/gweni/controls/tabControl.h
    source/controls/tabControl.cpp
    include/gweni/controls/tabStrip.h
    source/controls/tabStrip.cpp
    include/gweni/controls/terminal.h
    source/controls/terminal.cpp
    include/gweni/controls/text.h
    source/controls/text.cpp
    include/gweni/controls/textBox.h
    source/controls/textBox.cpp
    source/controls/textBoxNumeric.cpp
    include/gweni/controls/timeEdit.h
    source/controls/timeEdit.cpp
    include/gweni/controls/timeline.h
    source/controls/timeline.cpp
    include/gweni/controls/toolBar.h
    source/controls/toolBar.cpp
    include/gweni/controls/treeControl.h
    source/controls/treeControl.cpp
    include/gweni/controls/treeNode.h
    source/controls/treeNode.cpp
    include/gweni/controls/verticalScrollBar.h
    source/controls/verticalScrollBar.cpp
    include/gweni/controls/verticalSlider.h
    source/controls/verticalSlider.cpp
    include/gweni/controls/thumbnailGrid.h
    source/controls/thumbnailGrid.cpp
    include/gweni/controls/virtualList.h
    source/controls/virtualList.cpp
    include/gweni/controls/zoomPanel.h
    source/controls/zoomPanel.cpp
    include/gweni/controls/windowButtons.h
    include/gweni/controls/iconButton.h
    include/gweni/controls/windowCanvas.h
    source/controls/windowCanvas.cpp
    include/gweni/controls/windowControl.h
    source/controls/windowControl.cpp
)

set(GWENI_LAYOUT_SOURCES
    # layout
    include/gweni/controls/layout/flow.h
    source/controls/layout/flow.cpp
    include/gweni/controls/layout/layout.h
    source/controls/layout/layout.cpp
    include/gweni/controls/layout/position.h
    include/gweni/controls/layout/table.h
    source/controls/layout/table.cpp
    include/gweni/controls/layout/tile.h
)

set(GWENI_DIALOG_SOURCES
    # dialog
    include/gweni/controls/dialogs/fileOpen.h
    source/controls/dialog/fileOpen.cpp
    include/gweni/controls/dialogs/fileSave.h
    source/controls/dialog/fileSave.cpp
    include/gweni/controls/dialogs/folderOpen.h
    source/controls/dialog/folderOpen.cpp
    include/gweni/controls/dialogs/query.h
    include/gweni/controls/dialogs/dialog.h
    source/controls/dialog/dialog.cpp
    source/controls/dialog/query.cpp
)

set(GWENI_SKIN_SIMPLE_SOURCES
    #simple skin
    include/gweni/skins/simple/simple.h
)
set(GWENI_SKIN_TEXTURED_SOURCES
    #textured skin
    include/gweni/skins/textured/controlRenderer.h
    source/skins/textured/controlRenderer.cpp
    include/gweni/skins/textured/themeEntries.h
    source/skins/textured/themeEntries.cpp
    include/gweni/skins/textured/texturedControls.h
    source/skins/textured/texturedControls.cpp
    include/gweni/skins/textured/texturedPrimitives.h
    source/skins/textured/texturedPrimitives.cpp
    include/gweni/skins/textured/texturedSkin.h
    source/skins/textured/texturedSkin.cpp
    include/gweni/skins/textured/cinematic.h
    source/skins/textured/cinematic.cpp
)

set(GWENI_PLATFORM_SOURCES
#    source/platforms/allegro5Platform.cpp
    include/gweni/platforms/baseRender.h
    source/platforms/baseRender.cpp
    include/gweni/platforms/commonPlatform.h
    source/platforms/commonPlatform.cpp
    source/platforms/crossPlatform.cpp
    source/platforms/url.cpp
    source/platforms/urlTarget.h
    include/gweni/platforms/inputEvent.h
    source/platforms/inputEvent.cpp
    include/gweni/platforms/platform.h
    include/gweni/platforms/platformTypes.h
    include/gweni/platforms/windowProvider.h
)

set(GWENI_PROPERTY_SOURCES
    # property
    include/gweni/controls/property/baseProperty.h
    include/gweni/controls/property/checkBox.h
    include/gweni/controls/property/colorSelector.h
    include/gweni/controls/property/comboBox.h
    include/gweni/controls/property/text.h
)

set(GWENI_RENDER_SOURCES "")
# What gweni links: GWENI_ADDITIONAL_LIBRARIES publicly (what its public headers
# include, or what they need defined: an app compiling against them gets it),
# GWENI_PRIVATE_LIBRARIES privately (only gweni's sources use it; a static
# library still hands them to the app's link, as $<LINK_ONLY:...>). Every item
# is an imported target or a plain library name, so an installed gweni's
# exported targets name no path of this machine.
#
# imglib with every renderer or none: the textured skin loads its atlas with it.
# imglib and freetype-gl are OBJECT libraries (deps/): linked here, their
# objects go into libgweni.a. BUILD_INTERFACE keeps the targets themselves out
# of what an installed gweni exports (their headers are installed under
# include/gweni/third_party/, on its installed include path); their dependencies
# are gweni's own, by their imported targets (PNG::PNG, JPEG::JPEG here,
# freetype with the slot core).
find_package(PNG REQUIRED)
find_package(JPEG REQUIRED)
set(GWENI_ADDITIONAL_LIBRARIES $<BUILD_INTERFACE:imglib>)
set(GWENI_PRIVATE_LIBRARIES PNG::PNG JPEG::JPEG)
set(GWENI_COMPILE_DEFINITIONS "")

# RapidJSON is header-only, and public: utils/json.h includes it. vcpkg's
# config defines the imported INTERFACE target RapidJSON.
find_package(RapidJSON CONFIG REQUIRED)
list(APPEND GWENI_ADDITIONAL_LIBRARIES RapidJSON)

# glm, public: uiTypes.h and platformTypes.h include it, in every tree
find_package(glm CONFIG REQUIRED)
list(APPEND GWENI_ADDITIONAL_LIBRARIES glm::glm)

# md4c (MIT, plain C): the CommonMark parser text::parseMarkdown builds its
# blocks from; only source/text/markdown.cpp includes its header
find_package(md4c CONFIG REQUIRED)
list(APPEND GWENI_PRIVATE_LIBRARIES md4c::md4c)

# The slot core, with either renderer: SlotRenderer, the API-independent part
# of a retained renderer (the mirrors, the vertex packing, the text runs and
# fonts over freetype-gl, which is GL-free), the depth view, which draws through
# its view transform, and the fallback font. Nothing in it is GL.
if(GWENI_RENDER_OPENGL_CORE OR GWENI_RENDER_VULKAN)
    find_package(freetype CONFIG REQUIRED)

    # The built-in fallback font SlotRenderer::loadFont draws a missing or
    # unreadable face in: resources/OpenSans.ttf (Apache-2.0, see
    # resources/OpenSans-LICENSE.txt) as a byte array, generated into the build
    # tree whenever the font or the script changes.
    set(GWENI_FALLBACK_FONT ${GWENI_SOURCE_DIR}/resources/OpenSans.ttf)
    set(GWENI_FALLBACK_FONT_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/generated/fallbackFont.cpp)
    add_custom_command(
        OUTPUT ${GWENI_FALLBACK_FONT_SOURCE}
        COMMAND ${CMAKE_COMMAND} -DINPUT=${GWENI_FALLBACK_FONT}
            -DOUTPUT=${GWENI_FALLBACK_FONT_SOURCE} -DSYMBOL=fallbackFontData
            -P ${GWENI_SOURCE_DIR}/cmake/embedFile.cmake
        DEPENDS ${GWENI_FALLBACK_FONT} ${GWENI_SOURCE_DIR}/cmake/embedFile.cmake
        COMMENT "Embedding the fallback font ${GWENI_FALLBACK_FONT}"
        VERBATIM)

    list(APPEND GWENI_RENDER_SOURCES
        include/gweni/platforms/renderers/slotRenderer.h
        source/platforms/renderers/SlotRenderer/slotRenderer.cpp
        include/gweni/tools/depthView.h
        source/tools/depthView.cpp
        ${GWENI_FALLBACK_FONT_SOURCE}
    )
    # freetype-gl's headers are public (slotRenderer.h), FreeType's are not
    list(APPEND GWENI_ADDITIONAL_LIBRARIES $<BUILD_INTERFACE:freetype-gl>)
    list(APPEND GWENI_PRIVATE_LIBRARIES freetype)

    set(GWENI_COMPILE_DEFINITIONS ${GWENI_COMPILE_DEFINITIONS}
        GLM_HAS_TEMPLATE_ALIASES
    )
endif()

# OpenGLCore, SlotRenderer's GL backend: GL's headers and libraries (glApi.h),
# and the shader bodies embedded as text behind GL's prologue
if(GWENI_RENDER_OPENGL_CORE)
    # The programs' shader bodies, embedded here as text behind GL's prologue for
    # OpenGLCore alone; the Vulkan backend compiles the same bodies to SPIR-V
    # from wrappers that #include them (source/platforms/renderers/Vulkan/)
    set(GWENI_SHADER_DIR ${GWENI_SOURCE_DIR}/source/platforms/renderers/shaders)
    set(GWENI_SHADER_SOURCES "")
    foreach(shader primitive.vert:primitiveVertexGlsl primitive.frag:primitiveFragmentGlsl
            text.vert:textVertexGlsl text.frag:textFragmentGlsl)
        string(REPLACE ":" ";" shader "${shader}")
        list(GET shader 0 shaderName)
        list(GET shader 1 shaderSymbol)
        set(shaderOutput ${CMAKE_CURRENT_BINARY_DIR}/generated/${shaderSymbol}.cpp)
        add_custom_command(
            OUTPUT ${shaderOutput}
            COMMAND ${CMAKE_COMMAND} -DINPUT=${GWENI_SHADER_DIR}/${shaderName}.glsl
                -DOUTPUT=${shaderOutput} -DSYMBOL=${shaderSymbol}
                -P ${GWENI_SOURCE_DIR}/cmake/embedFile.cmake
            DEPENDS ${GWENI_SHADER_DIR}/${shaderName}.glsl ${GWENI_SOURCE_DIR}/cmake/embedFile.cmake
            COMMENT "Embedding the shader body ${shaderName}.glsl"
            VERBATIM)
        list(APPEND GWENI_SHADER_SOURCES ${shaderOutput})
    endforeach()

    list(APPEND GWENI_RENDER_SOURCES
        include/gweni/platforms/renderers/glApi.h
        include/gweni/platforms/renderers/openglCore.h
        source/platforms/renderers/OpenGLCore/openglCore.cpp
        ${GWENI_SHADER_SOURCES}
    )

    if(GWENI_GL_ES)
        # glApi.h's switch to the GLES headers, for the library and everything
        # linking it; EGL resolves the GLES extensions' entry points
        # (glMultiDrawElementsEXT), which libGLESv2 does not export
        find_package(OpenGL REQUIRED COMPONENTS GLES3 EGL)
        set(GWENI_ADDITIONAL_LIBRARIES ${GWENI_ADDITIONAL_LIBRARIES}
            OpenGL::GLES3
            OpenGL::EGL
        )
        # GLFW_INCLUDE_NONE: <GLFW/glfw3.h> would include the desktop <GL/gl.h>,
        # whose prototypes would let a call newer than GLES 3.0 compile
        set(GWENI_COMPILE_DEFINITIONS ${GWENI_COMPILE_DEFINITIONS} GWENI_GL_ES GLFW_INCLUDE_NONE)
    elseif(EMSCRIPTEN)
        # the web tree: Emscripten's <GLES3/gl3.h> (glApi.h defines GWENI_GL_ES
        # under __EMSCRIPTEN__ too) and its WebGL 2 library, which everything
        # linking OpenGLCore must link at version 2: without it a GLES 3.0 entry
        # point such as glTexSubImage3D's family has no implementation
        set(GWENI_COMPILE_DEFINITIONS ${GWENI_COMPILE_DEFINITIONS} GWENI_GL_ES GLFW_INCLUDE_NONE)
        set(GWENI_WEB_LINK_OPTIONS -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2)
    else()
        # desktop GL through glew (glApi.h). OpenGLCore links them itself:
        # freetype-gl, which once brought them in, is GL-free
        find_package(OpenGL REQUIRED)
        find_package(GLEW REQUIRED)
        set(GWENI_ADDITIONAL_LIBRARIES ${GWENI_ADDITIONAL_LIBRARIES}
            GLEW::GLEW
            OpenGL::GL
        )
    endif()
endif()

if(GWENI_RENDER_VULKAN)
    # gweni_vulkan, gweni_add_spirv and gweni_vulkan_test_environment
    include(${GWENI_SOURCE_DIR}/cmake/Vulkan.cmake)

    # so code (the library, the examples, the tests) can #if on it
    set(GWENI_COMPILE_DEFINITIONS ${GWENI_COMPILE_DEFINITIONS} GWENI_HAS_VULKAN)

    # renderer::Vulkan, the Vulkan backend of the slot core (above), with or
    # without the GL renderer
    list(APPEND GWENI_RENDER_SOURCES
        include/gweni/platforms/renderers/vulkan.h
        source/platforms/renderers/Vulkan/vulkan.cpp
    )
    set(GWENI_ADDITIONAL_LIBRARIES ${GWENI_ADDITIONAL_LIBRARIES} gweni_vulkan)
    set(GWENI_VULKAN_SHADERS
        source/platforms/renderers/Vulkan/primitive.vert
        source/platforms/renderers/Vulkan/primitive.frag
        source/platforms/renderers/Vulkan/text.vert
        source/platforms/renderers/Vulkan/text.frag
        source/platforms/renderers/Vulkan/textSingle.frag
    )
endif()

set(GWENI_STD_FILESYSTEM 1)
set(GWENI_EXPERIMENTAL_FILESYSTEM 2)
set(GWENI_BOOST 3)

set(GWENI_COMPILE_DEFINITIONS ${GWENI_COMPILE_DEFINITIONS} "GWENI_STD_FILESYSTEM=${GWENI_STD_FILESYSTEM}")
set(GWENI_COMPILE_DEFINITIONS ${GWENI_COMPILE_DEFINITIONS} "GWENI_EXPERIMENTAL_FILESYSTEM=${GWENI_EXPERIMENTAL_FILESYSTEM}")
set(GWENI_COMPILE_DEFINITIONS ${GWENI_COMPILE_DEFINITIONS} "GWENI_BOOST=${GWENI_BOOST}")

if(GWENI_DEBUG_LOGGING)
    set(GWENI_COMPILE_DEFINITIONS ${GWENI_COMPILE_DEFINITIONS} "GWENI_DEBUG_LOGGING")
endif()

set(GWENI_USE_FILESYSTEM GWENI_STD_FILESYSTEM)

if(${CMAKE_SYSTEM_NAME} STREQUAL "Android")
    #filesystem seems to be missing from NDK
    set(GWENI_USE_FILESYSTEM GWENI_BOOST)

    find_package(Boost CONFIG REQUIRED system filesystem)

    set(GWENI_ADDITIONAL_LIBRARIES ${GWENI_ADDITIONAL_LIBRARIES}
        "Boost::system"
        "Boost::filesystem"
    )
else()
    if("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
        if(CMAKE_CXX_COMPILER_VERSION VERSION_GREATER 7.0)
            set(GWENI_USE_FILESYSTEM ${GWENI_STD_FILESYSTEM})
        endif()
    elseif("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU")
        set(GWENI_USE_FILESYSTEM ${GWENI_EXPERIMENTAL_FILESYSTEM})
        if(CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 8.0)
            set(GWENI_USE_FILESYSTEM ${GWENI_STD_FILESYSTEM})
            # Append, don't overwrite: this list already holds md4c, libpng,
            # libjpeg and FreeType.
            list(APPEND GWENI_PRIVATE_LIBRARIES stdc++fs)
        endif()
    endif()
endif()

set(GWENI_COMPILE_DEFINITIONS ${GWENI_COMPILE_DEFINITIONS} "GWENI_USE_FILESYSTEM=${GWENI_USE_FILESYSTEM}")


#set(GWENI_RENDER_SOURCES
#    include/gweni/Renderers/${GWENI_RENDERER_NAME}.h
#    renderers/${GWENI_RENDERER_NAME}/${GWENI_RENDERER_NAME}.cpp
#    source/Platforms/${GWENI_PLATFORM_NAME}.cpp
#)

# header folder groups
source_group("" FILES ${GWENI_HEADERS} ${GWENI_SOURCES})
source_group("controls" FILES ${GWENI_CONTROL_SOURCES})
source_group("tools" FILES ${GWENI_TOOL_SOURCES})
source_group("dialogs" FILES ${GWENI_DIALOG_SOURCES})
source_group("layouts" FILES ${GWENI_LAYOUT_SOURCES})
source_group("skins\\simple" FILES ${GWENI_SKIN_SIMPLE_SOURCES})
source_group("skins\\textured" FILES ${GWENI_SKIN_TEXTURED_SOURCES})
source_group("platforms" FILES ${GWENI_PLATFORM_SOURCES})
source_group("platforms\\renderers" FILES ${GWENI_RENDER_SOURCES})
source_group("properties" FILES ${GWENI_PROPERTY_SOURCES})

# gweni library: a static library in every tree, in-tree as installed, so
# what the suite tests is what an app links. The linker takes an object out of
# libgweni.a only for a symbol something references, so a translation unit that
# only registers itself from static initializers (the textured skin's renderers,
# texturedControls.cpp) needs an anchor function its users call
# (registerTexturedRenderers(), from TexturedSkin's constructor).
add_library(gweni STATIC
    ${GWENI_SOURCES}
    ${GWENI_CONTROL_SOURCES}
    ${GWENI_TOOL_SOURCES}
    ${GWENI_LAYOUT_SOURCES}
    ${GWENI_DIALOG_SOURCES}
    ${GWENI_PROPERTY_SOURCES}
    ${GWENI_SKIN_SIMPLE_SOURCES}
    ${GWENI_SKIN_TEXTURED_SOURCES}
    ${GWENI_PLATFORM_SOURCES}
    ${GWENI_RENDER_SOURCES}
)
# the name an app writes whether it takes gweni with add_subdirectory or
# find_package
add_library(gweni::gweni ALIAS gweni)

# The rest of what an app gets either way: gweni_add_resources,
# GWENI_RESOURCE_DIR and gweni_RENDER_OPENGL_CORE, gweni_RENDER_VULKAN and
# gweni_GL_ES, which the installed package's gweniConfig.cmake defines from the
# same list and values (the install section below). Here, before the examples:
# HelloWindow calls gweni_add_resources.
#
# The textured skin's files, what gweni_add_resources gives an app: the atlas
# and its description, the default face's four styles, the mono face (the glyph
# fallback chain's first), each with its license. Not the demos' images and
# faces, nor the lazy CJK face (resources-lazy/).
set(GWENI_SKIN_RESOURCE_FILES
    DefaultSkin.json
    DefaultSkin.png
    OpenSans.ttf
    OpenSans-Bold.ttf
    OpenSans-Italic.ttf
    OpenSans-BoldItalic.ttf
    OpenSans-LICENSE.txt
    DejaVuSansMono.ttf
    DejaVuSansMono-Bold.ttf
    DejaVuSansMono-Oblique.ttf
    DejaVuSansMono-BoldOblique.ttf
    DejaVuSansMono-LICENSE.txt)
# what the tree is built with, for an app to choose its renderer by
foreach(option GWENI_RENDER_OPENGL_CORE GWENI_RENDER_VULKAN GWENI_GL_ES)
    if(${option})
        set(GWENI_CONFIG_${option} ON)
    else()
        set(GWENI_CONFIG_${option} OFF)
    endif()
endforeach()
if(EMSCRIPTEN AND GWENI_RENDER_OPENGL_CORE)
    # the web's GL is WebGL 2, GLES 3.0 (GWENI_GL_ES is defined there without the option)
    set(GWENI_CONFIG_GWENI_GL_ES ON)
endif()
# The skin's files staged as the package installs them (share/gweni/resources),
# at configure time: the web's gweni_add_resources globs them then. A listed
# file's edit re-runs the configure (configure_file), which rewrites a copy
# only when its content changed; a file no longer listed is removed.
set(GWENI_RESOURCE_DIR ${CMAKE_CURRENT_BINARY_DIR}/share/gweni/resources)
foreach(file IN LISTS GWENI_SKIN_RESOURCE_FILES)
    configure_file(${GWENI_SOURCE_DIR}/resources/${file} ${GWENI_RESOURCE_DIR}/${file} COPYONLY)
endforeach()
file(GLOB gweni_staged_resources RELATIVE ${GWENI_RESOURCE_DIR} ${GWENI_RESOURCE_DIR}/*)
foreach(file IN LISTS gweni_staged_resources)
    if(NOT file IN_LIST GWENI_SKIN_RESOURCE_FILES)
        file(REMOVE_RECURSE ${GWENI_RESOURCE_DIR}/${file})
    endif()
endforeach()
set(gweni_RENDER_OPENGL_CORE ${GWENI_CONFIG_GWENI_RENDER_OPENGL_CORE})
set(gweni_RENDER_VULKAN ${GWENI_CONFIG_GWENI_RENDER_VULKAN})
set(gweni_GL_ES ${GWENI_CONFIG_GWENI_GL_ES})
include(${GWENI_SOURCE_DIR}/cmake/gweniResources.cmake)
if(NOT GWENI_TOP_LEVEL)
    # to the directory that called add_subdirectory, as find_package's reach
    # the one it ran in (the function is global)
    set(GWENI_RESOURCE_DIR ${GWENI_RESOURCE_DIR} PARENT_SCOPE)
    set(gweni_RENDER_OPENGL_CORE ${gweni_RENDER_OPENGL_CORE} PARENT_SCOPE)
    set(gweni_RENDER_VULKAN ${gweni_RENDER_VULKAN} PARENT_SCOPE)
    set(gweni_GL_ES ${gweni_GL_ES} PARENT_SCOPE)
endif()

gweni_set_warnings(gweni)

if(TARGET freetype-gl)
    # The vendored freetype-gl's headers ahead of every dependency's, gweni's
    # own and its in-tree users': they are -isystem (deps/), as vcpkg_installed's
    # include/ is, which comes first through RapidJSON's and glm's targets, and
    # with vcpkg's freetype-gl port installed beside gweni (an app's manifest,
    # vcpkg_port) holds an unpatched <freetype-gl/...>
    target_include_directories(gweni SYSTEM BEFORE PUBLIC
        $<BUILD_INTERFACE:${GWENI_SOURCE_DIR}/deps/freetype-gl/include>)
endif()

# include/ and the generated <gweni/version.h> in the tree; installed, both are
# include/, and the vendored freetype-gl's and imglib's headers are
# include/gweni/third_party/ (in the tree those come with the OBJECT targets).
# third_party first: installed by vcpkg, include/ is vcpkg_installed's, where
# vcpkg's own freetype-gl port puts an unpatched <freetype-gl/...>, so the
# other order would compile slotRenderer.h against it (an app's own include
# directory ahead of gweni's can still put it first)
target_include_directories(gweni PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/include>
    $<BUILD_INTERFACE:${GWENI_GENERATED_INCLUDE_DIR}>
    $<INSTALL_INTERFACE:include/gweni/third_party>
    $<INSTALL_INTERFACE:include>)
target_link_libraries(gweni
    PUBLIC ${GWENI_ADDITIONAL_LIBRARIES}
    PRIVATE ${GWENI_PRIVATE_LIBRARIES})

target_compile_definitions(gweni PUBLIC ${GWENI_COMPILE_DEFINITIONS})
if(GWENI_VULKAN_SHADERS)
    # renderer::Vulkan's SPIR-V, each wrapper #including its body from shaders/
    gweni_add_spirv(gweni ${GWENI_VULKAN_SHADERS})
endif()
if(EMSCRIPTEN)
    # crossPlatform.cpp's EM_JS functions hand strings back through
    # stringToNewUTF8, which calls malloc from JavaScript, so malloc must be a
    # wasm export. Emscripten exports a JS library function's native
    # dependencies only for the functions it knows before linking, which an
    # EM_JS_DEPS in an archive member is not: gweni says so itself, additively
    # (an app's own -sEXPORTED_FUNCTIONS is left as it is).
    list(APPEND GWENI_WEB_LINK_OPTIONS "-Wl,--export-if-defined=malloc")
    # C++ exceptions caught as natively (the directory-level -fexceptions near
    # the top): an app's link without it turns catching off, and a throw gweni
    # catches itself (std::filesystem's, texturedSkin.cpp) aborts the page.
    # Given here so every app linking gweni, installed or not, links with it.
    list(APPEND GWENI_WEB_LINK_OPTIONS -fexceptions)
endif()
if(GWENI_WEB_LINK_OPTIONS)
    target_link_options(gweni INTERFACE ${GWENI_WEB_LINK_OPTIONS})
endif()

# A backend's public headers need that backend's dependencies, so they are
# installed, and compiled alone by the tests' header check (gweni_header_check,
# tests/CMakeLists.txt), only in a tree that builds the backend. Paths are
# relative to include/.
set(GWENI_UNBUILT_BACKEND_HEADERS)
if(NOT GWENI_RENDER_OPENGL_CORE)
    # glew or the GLES headers come with the GL renderer
    list(APPEND GWENI_UNBUILT_BACKEND_HEADERS
        gweni/platforms/renderers/glApi.h
        gweni/platforms/renderers/openglCore.h)
endif()
if(NOT GWENI_RENDER_OPENGL_CORE AND NOT GWENI_RENDER_VULKAN)
    # freetype-gl and the slot core come with either renderer
    list(APPEND GWENI_UNBUILT_BACKEND_HEADERS
        gweni/platforms/renderers/slotRenderer.h
        gweni/tools/depthView.h)
endif()
if(NOT GWENI_RENDER_VULKAN)
    # volk comes with the vcpkg feature vulkan
    list(APPEND GWENI_UNBUILT_BACKEND_HEADERS gweni/platforms/renderers/vulkan.h)
endif()

# gweni_app (cmake/App.cmake), the window and headless app shell: built with
# the GL renderer unless GWENI_BUILD_APP is off. Its headers need GLFW's and
# EGL's, so in a tree without it they are left out like a backend's.
include(${GWENI_SOURCE_DIR}/cmake/App.cmake)
if(NOT TARGET gweni_app)
    list(APPEND GWENI_UNBUILT_BACKEND_HEADERS ${GWENI_APP_HEADERS})
endif()

if(GWENI_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif(GWENI_BUILD_EXAMPLES)

# after examples: the process-level tests drive the ControlTest target
if(GWENI_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif(GWENI_BUILD_TESTS)

# gweni_bench (bench/): needs gweni_capture from the examples (built with
# gweni_app, examples/openglcore/), and registers its smoke test with the
# tests. Not in the web tree: the browser runs captures, not timed scenes.
if(GWENI_BUILD_TESTS AND GWENI_BUILD_EXAMPLES AND TARGET gweni_capture AND NOT EMSCRIPTEN)
    add_subdirectory(bench)
endif()

# the Python module gweni (python/), on gweni_app; after the tests, which it
# registers its own beside
# a wheel (scikit-build-core sets SKBUILD) is the module; one without it is an error
if(SKBUILD AND NOT GWENI_BUILD_PYTHON)
    message(FATAL_ERROR "gweni: a wheel build needs GWENI_BUILD_PYTHON=ON (tools/build_wheel.sh passes it)")
endif()
if(GWENI_BUILD_PYTHON)
    add_subdirectory(python)
endif()

# The installed package, one prefix for cmake --install (and a vcpkg port):
#   lib/libgweni.a                  gweni, with freetype-gl's and imglib's objects
#   lib/libgweni_app.a              gweni_app (cmake/App.cmake), where it is built
#   include/gweni/**                the public headers (the built backends' only)
#   include/gweni/third_party/      the vendored freetype-gl and imglib headers
#                                   (deps/CMakeLists.txt)
#   share/gweni/gweniConfig.cmake   find_package(gweni CONFIG): the gweni::gweni
#                                   target (and gweni::app where gweni_app is
#                                   built), its dependencies, GWENI_RESOURCE_DIR
#                                   and gweni_add_resources (gweniResources.cmake)
#   share/gweni/resources/          the textured skin's files
#                                   (GWENI_SKIN_RESOURCE_FILES, staged at that
#                                   path in the tree too for add_subdirectory)
include(CMakePackageConfigHelpers)
set(GWENI_INSTALL_CMAKE_DIR share/gweni)
set(GWENI_INSTALL_RESOURCE_DIR share/gweni/resources)

set(gweni_install_header_excludes)
# gweni/app/ is in GWENI_UNBUILT_BACKEND_HEADERS where gweni_app is not built:
# installed, it compiles with gweni::app
foreach(header IN LISTS GWENI_UNBUILT_BACKEND_HEADERS)
    string(REPLACE "." "\\." header_regex "${header}")
    list(APPEND gweni_install_header_excludes REGEX "/${header_regex}$" EXCLUDE)
endforeach()
if(NOT GWENI_RENDER_OPENGL_CORE AND NOT GWENI_RENDER_VULKAN)
    # every header in it is a backend's: leave out the directory itself, which
    # would be installed empty (a vcpkg post-build warning)
    list(APPEND gweni_install_header_excludes REGEX "/gweni/platforms/renderers$" EXCLUDE)
endif()
if(NOT TARGET gweni_app)
    # the same for gweni/app/, every header of which is gweni_app's
    list(APPEND gweni_install_header_excludes REGEX "/gweni/app$" EXCLUDE)
endif()
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/gweni
        DESTINATION include
        ${gweni_install_header_excludes}
)
install(FILES ${GWENI_GENERATED_INCLUDE_DIR}/gweni/version.h
        DESTINATION include/gweni
)

# The library and the interface targets its exported link names: gweni_vulkan
# (cmake/Vulkan.cmake), as gweni::gweni_vulkan; and gweni_app as gweni::app,
# with on the web the INTERFACE glfw target it links (emscripten-glfw's port
# options, cmake/App.cmake), as gweni::glfw
set(gweni_export_targets gweni)
if(TARGET gweni_vulkan)
    list(APPEND gweni_export_targets gweni_vulkan)
endif()
if(TARGET gweni_app)
    set_target_properties(gweni_app PROPERTIES EXPORT_NAME app)
    list(APPEND gweni_export_targets gweni_app)
    if(EMSCRIPTEN)
        list(APPEND gweni_export_targets glfw)
    endif()
endif()
install(TARGETS ${gweni_export_targets}
        EXPORT gweniTargets
        RUNTIME DESTINATION bin
        LIBRARY DESTINATION lib
        ARCHIVE DESTINATION lib
)
install(EXPORT gweniTargets
        NAMESPACE gweni::
        DESTINATION ${GWENI_INSTALL_CMAKE_DIR}
)

# What gweniConfig.cmake finds before it loads the targets: every imported
# target gweni's exported link interface names, as this tree found it
set(GWENI_CONFIG_DEPENDENCIES
    "find_dependency(RapidJSON CONFIG)"
    "find_dependency(glm CONFIG)"
    "find_dependency(md4c CONFIG)"
    "find_dependency(PNG)"
    "find_dependency(JPEG)")
if(GWENI_RENDER_OPENGL_CORE OR GWENI_RENDER_VULKAN)
    list(APPEND GWENI_CONFIG_DEPENDENCIES "find_dependency(freetype CONFIG)")
endif()
if(GWENI_RENDER_OPENGL_CORE AND NOT EMSCRIPTEN)
    if(GWENI_GL_ES)
        list(APPEND GWENI_CONFIG_DEPENDENCIES "find_dependency(OpenGL COMPONENTS GLES3 EGL)")
    else()
        list(APPEND GWENI_CONFIG_DEPENDENCIES
            "find_dependency(OpenGL)"
            "find_dependency(GLEW)")
    endif()
endif()
if(GWENI_RENDER_VULKAN)
    list(APPEND GWENI_CONFIG_DEPENDENCIES
        "find_dependency(VulkanHeaders CONFIG)"
        "find_dependency(volk CONFIG)")
endif()
# gweni::app's: GLFW (vcpkg's glfw3; on the web the exported gweni::glfw) and,
# natively, EGL, its headless path
if(TARGET gweni_app AND NOT EMSCRIPTEN)
    list(APPEND GWENI_CONFIG_DEPENDENCIES "find_dependency(glfw3 CONFIG)")
    if(UNIX AND NOT APPLE)
        list(APPEND GWENI_CONFIG_DEPENDENCIES "find_dependency(OpenGL COMPONENTS EGL)")
    endif()
endif()
if(GWENI_USE_FILESYSTEM STREQUAL "GWENI_BOOST")
    list(APPEND GWENI_CONFIG_DEPENDENCIES
        "find_dependency(Boost CONFIG COMPONENTS system filesystem)")
endif()
string(REPLACE ";" "\n" GWENI_CONFIG_DEPENDENCIES "${GWENI_CONFIG_DEPENDENCIES}")
# what the package was built with, for an app to choose its renderer by:
# GWENI_CONFIG_*, worked out beside the gweni::gweni alias

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/gweniConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/gweniConfig.cmake
    INSTALL_DESTINATION ${GWENI_INSTALL_CMAKE_DIR}
    PATH_VARS GWENI_INSTALL_RESOURCE_DIR)
# 0.x: a minor version is an incompatible one
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/generated/gweniConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMinorVersion)
install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/generated/gweniConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/generated/gweniConfigVersion.cmake
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/gweniResources.cmake
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mirrorDirectory.cmake
        DESTINATION ${GWENI_INSTALL_CMAKE_DIR}
)

# The textured skin's files (GWENI_SKIN_RESOURCE_FILES, the list the tree
# stages for add_subdirectory), what gweni_add_resources gives an app
list(TRANSFORM GWENI_SKIN_RESOURCE_FILES PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/resources/
    OUTPUT_VARIABLE gweni_skin_resource_paths)
install(FILES ${gweni_skin_resource_paths}
        DESTINATION ${GWENI_INSTALL_RESOURCE_DIR}
)
