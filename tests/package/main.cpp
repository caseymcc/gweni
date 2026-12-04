/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  package_consumer: an app built against an installed gweni (cmake --install
 *  of the tree into a scratch prefix, tests/packageConsumer.cmake), with
 *  nothing of gweni's own trees: find_package(gweni), gweni::gweni and
 *  gweni_add_resources (CMakeLists.txt beside it), its own GL context, and the
 *  library's createVulkanDevice. On each renderer the package was built with
 *  (PACKAGE_HAS_GL, GWENI_HAS_VULKAN) it puts a Label, a Button, a
 *  CheckBoxWithLabel, a TextBox and a MyGauge (myGauge.h: a control and
 *  textured renderer of the consumer's own, with theme entries of its own,
 *  registered by acme::registerMyGauge() at the start of main, as gweni's own
 *  Button renderer is replaced by ReplacementButton) on a canvas with the
 *  textured skin loaded from the resources/ gweni_add_resources put beside the
 *  executable (RelativeToExecutablePaths, as an app does), clears, updates and
 *  renders one frame and reads it back, and fails, with one line naming it, if
 *  - the skin config or the skin's default font does not load from there;
 *  - a control type has no skin renderer (the textured renderers' object is
 *    dropped from libgweni.a without its anchor, registerTexturedRenderers);
 *  - any report list is not empty (typesWithoutSkinRenderer, typeNameClashes,
 *    duplicateRenderers, unknownRendererReplacements, lateRendererReplacements,
 *    themeEntryNameClashes, lateThemeEntries);
 *  - the gauge is not drawn by its own renderer, a pixel inside its frame (and
 *    outside the fill) is not MyGaugeFrame's colour or one inside its fill not
 *    MyGaugeFill's;
 *  - a value change writes any primitive slot but the fill's, or a glyph slot
 *    of any text but the value label's, or none of its glyphs; a settled frame
 *    after it writes anything;
 *  - a theme file of the consumer's own (GaugeTheme, written at run time and
 *    read with loadThemeFile, then ThemeEditor::applyToCanvas) does not give
 *    those two pixels its MyGaugeFrame and MyGaugeFill colours, or no pixel of
 *    the value label is near its MyGaugeText colour (one was near
 *    MyGaugeText's default before it; 16 levels a channel, a glyph's most
 *    covered pixel);
 *  - the Button's pixel left of its text is not ReplacementButton's colour;
 *  - the frame is one flat colour;
 *  - the Vulkan device reports an error.
 *  The theme is given back (applyTheme) before the next backend's frame.
 *
 *  The GL context is surfaceless EGL with an offscreen framebuffer, desktop GL
 *  3.3 core through glew or, with GWENI_GL_ES (the GLES tree), GLES 3.0. The
 *  Vulkan device is validated when GWENI_VULKAN_VALIDATION=1, which the test
 *  sets.
 *
 *  On the web (package_consumer_web, run in headless Chromium by
 *  tests/web/run.mjs) the context is WebGL 2 on the page's #canvas, reported
 *  to the page through Module.gweniWebGLContext as run.mjs requires, with the
 *  same offscreen framebuffer; the resources are the ones gweni_add_resources
 *  preloaded at /resources. It also fails unless the library's
 *  EMSCRIPTEN_KEEPALIVE functions, which gweni's own JavaScript calls back
 *  (gweni_platform_url_changed on popstate, gweni_lazy_face_arrived when a
 *  lazy face's fetch ends), are on Module: an object of libgweni.a left out of
 *  the link takes its exports with it.
 */
#include <gweni/controls/button.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/checkBox.h>
#include <gweni/controls/label.h>
#include <gweni/controls/textBox.h>
#include <gweni/platforms/commonPlatform.h>
#include <gweni/platforms/renderers/slotRenderer.h>
#include <gweni/skins/textured/controlRenderer.h>
#include <gweni/skins/textured/texturedSkin.h>
#include <gweni/skins/textured/themeEntries.h>
#include <gweni/tools/themeEditor.h>

#include "myGauge.h"

#ifdef PACKAGE_HAS_GL
#include <gweni/platforms/renderers/glApi.h>
#include <gweni/platforms/renderers/openglCore.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#else
#include <EGL/egl.h>
#include <EGL/eglext.h>
#endif
#endif
#ifdef GWENI_HAS_VULKAN
#include <gweni/platforms/renderers/vulkan.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace
{

using namespace gweni;

constexpr int Width=320;
constexpr int Height=200;

bool fail(const char *backend, const std::string &message)
{
    std::fprintf(stderr, "package_consumer: %s: %s\n", backend, message.c_str());
    return false;
}

//! A replacement for gweni's own Button renderer: one slot in a colour no
//! gweni surface has, so the pixel says whose renderer drew it. It casts to
//! nothing: every Button subclass without a renderer of its own reaches it.
class ReplacementButton: public skin::textured::ControlRenderer<ReplacementButton>
{
public:
    inline static const std::string_view name="Button";

    static const skin::textured::tokyonight::Surface &surface()
    {
        static const skin::textured::tokyonight::Surface look{
            Color(1, 254, 3), Color(1, 254, 3), Color(1, 254, 3), 0.0f, 0.0f};
        return look;
    }

    static void staticInit(skin::textured::TexturedSkin *) {}

    void update(renderer::Base *renderer, controls::Base *control) override
    {
        if(control->getStateChange() != controls::StateChange_Nothing)
            skin::textured::tokyonight::paintSurface(renderer, m_primitives.data(), control, surface());
    }
};

//! The theme file the consumer ships: its own entries, by name.
const char *const GaugeTheme=
    "{\"surfaces\": {\"MyGaugeFrame\": {\"top\": [90, 30, 60], \"bottom\": [90, 30, 60]},"
    " \"MyGaugeFill\": {\"top\": [40, 200, 120], \"bottom\": [40, 200, 120]}},"
    " \"textColors\": {\"MyGaugeText\": [255, 230, 0]}}\n";

//! The RGBA pixel at device (x, y) of a top-down frame Width wide.
Color pixelAt(const std::vector<uint8_t> &pixels, int x, int y)
{
    const size_t at=(size_t(y)*Width+x)*4;

    return Color(pixels[at], pixels[at+1], pixels[at+2], pixels[at+3]);
}

std::string colorText(const Color &color)
{
    return std::to_string(color.r)+","+std::to_string(color.g)+","+std::to_string(color.b)+","+std::to_string(color.a);
}

//! Every primitive and text id the controls under \p control (it included) hold.
void subtreeIds(const controls::Base *control, std::set<size_t> &primitives, std::set<size_t> &texts)
{
    if(const skin::Control *skinControl=control->getSkinControl())
    {
        std::vector<size_t> primitiveIds;
        std::vector<size_t> textIds;

        skinControl->appendIds(primitiveIds, textIds);
        primitives.insert(primitiveIds.begin(), primitiveIds.end());
        texts.insert(textIds.begin(), textIds.end());
    }
    for(const controls::Base *child : control->getActualChildren())
        subtreeIds(child, primitives, texts);
}

//! The report lists that must be empty: nothing named twice, no late or unknown replace.
bool reportsEmpty(const char *backend)
{
    const std::pair<const char *, std::vector<std::string>> lists[]={
        {"control types without a skin renderer", controls::typesWithoutSkinRenderer()},
        {"control type names two classes have", controls::typeNameClashes()},
        {"renderer names registered twice", skin::textured::duplicateRenderers()},
        {"replaced renderer names with no renderer", skin::textured::unknownRendererReplacements()},
        {"renderers replaced after being handed out", skin::textured::lateRendererReplacements()},
        {"theme entry names taken", skin::textured::themeEntryNameClashes()},
        {"theme entries added after a skin's init()", skin::textured::lateThemeEntries()},
    };
    bool ok=true;

    for(const auto &list : lists)
    {
        if(list.second.empty())
            continue;

        std::string names;
        for(const std::string &name : list.second)
            names+=" "+name;
        ok=fail(backend, std::string(list.first)+":"+names);
    }
    return ok;
}

//! The gauge on \p canvas: drawn by its own renderer in its theme's colours,
//! a value change writing its fill's slot and its text's glyphs alone, a
//! settled frame nothing, and the theme file's entries changing its pixels.
bool checkGauge(renderer::SlotRenderer &renderer, skin::textured::TexturedSkin &skin,
    controls::Canvas *canvas, acme::MyGauge *gauge, const char *backend)
{
    auto frame=[&](std::vector<uint8_t> &pixels)
    {
        renderer.clearTarget(Color(0, 0, 0, 255));
        canvas->updateCanvas();
        canvas->renderCanvas();
        renderer.readPixels(Width, Height, pixels);
    };

    const skin::Control *skinControl=gauge->getSkinControl();

    // its own renderer, the one registered under its type name
    if(!dynamic_cast<const acme::MyGaugeRenderer *>(skinControl))
        return fail(backend, std::string("the gauge (type ")+gauge->getTypeName()
            +") is not drawn by its own renderer, MyGaugeRenderer");

    // a point inside the frame and outside the fill (left of the label), and one inside the fill
    const Point origin=gauge->localPosToCanvas();
    const Rect fill=gauge->fillRect();
    const Point inFrame(origin.x+fill.x+fill.w+20, origin.y+gauge->getHeight()/2);
    const Point inFill(origin.x+fill.x+fill.w/2, origin.y+gauge->getHeight()/2);
    std::vector<uint8_t> pixels;

    frame(pixels);
    if(!(pixelAt(pixels, inFrame.x, inFrame.y) == acme::gaugeFrame().top))
        return fail(backend, "the gauge's frame pixel is "+colorText(pixelAt(pixels, inFrame.x, inFrame.y))
            +", not MyGaugeFrame's "+colorText(acme::gaugeFrame().top));
    if(!(pixelAt(pixels, inFill.x, inFill.y) == acme::gaugeFill().top))
        return fail(backend, "the gauge's fill pixel is "+colorText(pixelAt(pixels, inFill.x, inFill.y))
            +", not MyGaugeFill's "+colorText(acme::gaugeFill().top));

    // a value change: the fill's slot and the value text's glyphs alone
    std::set<size_t> labelPrimitives;
    std::set<size_t> labelTexts;

    subtreeIds(gauge->valueLabel(), labelPrimitives, labelTexts);

    const size_t fillId=skinControl->getPrimitives()[1];

    gauge->setValue(gauge->getValue()+1);
    frame(pixels);

    const std::vector<size_t> &written=renderer.writtenPrimitiveIds();

    if(written != std::vector<size_t>{fillId})
        return fail(backend, "a value change wrote "+std::to_string(written.size())
            +" primitive slots, not the fill's alone");
    if(renderer.writtenTextIds().empty())
        return fail(backend, "a value change wrote no glyph of its text");
    for(const renderer::WrittenText &text : renderer.writtenTextIds())
    {
        if(!labelTexts.count(text.textId))
            return fail(backend, "a value change wrote glyphs of text id "+std::to_string(text.textId)
                +", not the value text's");
    }
    frame(pixels);
    if(!renderer.writtenPrimitiveIds().empty() || !renderer.writtenTextIds().empty())
        return fail(backend, "a settled frame wrote slots");

    // the consumer's own theme file sets its entries by name
    const Rect label=gauge->valueLabel()->getBounds();
    const Point labelOrigin=gauge->valueLabel()->localPosToCanvas();
    const std::vector<uint8_t> before=pixels;
    const skin::textured::TexturedSkin::ThemeValues opened=skin.captureTheme();

    {
        std::ofstream file("package_consumer_theme.json", std::ios::binary);
        file<<GaugeTheme;
    }
    if(!skin.loadThemeFile("package_consumer_theme.json"))
        return fail(backend, "the consumer's theme file did not load");
    tools::ThemeEditor::applyToCanvas(canvas);
    frame(pixels);

    bool ok=true;

    if(!(pixelAt(pixels, inFrame.x, inFrame.y) == Color(90, 30, 60)))
        ok=fail(backend, "the theme's MyGaugeFrame did not reach the frame pixel ("
            +colorText(pixelAt(pixels, inFrame.x, inFrame.y))+")");
    if(!(pixelAt(pixels, inFill.x, inFill.y) == Color(40, 200, 120)))
        ok=fail(backend, "the theme's MyGaugeFill did not reach the fill pixel ("
            +colorText(pixelAt(pixels, inFill.x, inFill.y))+")");

    // a glyph's most covered pixels are near the text colour (the frame under
    // the label changes too, so a changed pixel alone would not tell; at 11 px
    // no pixel is quite fully covered, hence the 16 levels)
    auto shows=[&](const std::vector<uint8_t> &frame, const Color &color)
    {
        auto near=[](int a, int b) { return std::abs(a-b) <= 16; };

        for(int y=labelOrigin.y; y < labelOrigin.y+label.h; ++y)
        {
            for(int x=labelOrigin.x; x < labelOrigin.x+label.w; ++x)
            {
                const Color pixel=pixelAt(frame, x, y);

                if(near(pixel.r, color.r) && near(pixel.g, color.g) && near(pixel.b, color.b))
                    return true;
            }
        }
        return false;
    };

    if(!shows(before, Color(240, 240, 240)))
        ok=fail(backend, "the value text shows no pixel of MyGaugeText's default colour");
    if(!shows(pixels, Color(255, 230, 0)))
        ok=fail(backend, "the theme's MyGaugeText shows in no pixel of the value text");

    // the next backend starts from the compiled theme again
    skin.applyTheme(opened);
    return ok;
}

//! One frame of the four controls on \a renderer, read back and checked
bool drawFrame(renderer::SlotRenderer &renderer, const char *backend)
{
    skin::textured::TexturedSkin skin(&renderer);

    if(!skin.init("DefaultSkin.json"))
        return fail(backend, "the textured skin did not load DefaultSkin.json from the resources/ beside the executable");
    if(renderer.loadFont(skin.getDefaultFont()) != Font::Status::Loaded)
        return fail(backend, "the skin's default font did not load from the resources/ beside the executable");

    controls::Canvas *canvas=new controls::Canvas(&skin);
    canvas->setSize(Width, Height);

    controls::Label *label=canvas->newChild<controls::Label>();
    label->setText("gweni from a package");
    label->setBounds(10, 10, 200, 20);
    controls::Button *button=canvas->newChild<controls::Button>();
    button->setText("Button");
    button->setBounds(10, 40, 100, 24);
    controls::CheckBoxWithLabel *check=canvas->newChild<controls::CheckBoxWithLabel>();
    check->label()->setText("Check");
    check->checkBox()->setChecked(true);
    check->setBounds(10, 74, 150, 20);
    controls::TextBox *text=canvas->newChild<controls::TextBox>();
    text->setText("text");
    text->setBounds(10, 104, 150, 24);
    acme::MyGauge *gauge=canvas->newChild<acme::MyGauge>();
    gauge->setValue(3);
    gauge->setBounds(10, 140, 200, 30);

    renderer.clearTarget(Color(0, 0, 0, 255));
    canvas->updateCanvas();
    canvas->renderCanvas();

    std::vector<uint8_t> pixels;
    renderer.readPixels(Width, Height, pixels);

    // the replacement Button renderer drew the Button: left of its text, on its middle row
    const Color buttonPixel=pixelAt(pixels, 15, 52);
    const bool gaugeOk=checkGauge(renderer, skin, canvas, gauge, backend);

    delete canvas;

    if(!reportsEmpty(backend) || !gaugeOk)
        return false;
    if(!(buttonPixel == ReplacementButton::surface().top))
        return fail(backend, "the Button's pixel is "+colorText(buttonPixel)
            +", not the replacement renderer's "+colorText(ReplacementButton::surface().top));
    if(pixels.size() != size_t(Width)*Height*4)
        return fail(backend, "readPixels returned the wrong size");

    std::set<uint32_t> colors;
    for(size_t i=0; i < pixels.size(); i+=4)
    {
        uint32_t color;
        std::memcpy(&color, &pixels[i], 4);
        colors.insert(color);
    }
    if(colors.size() < 2)
        return fail(backend, "the frame is one flat colour: nothing was drawn");

    std::printf("package_consumer: %s: %dx%d frame, %zu colours\n", backend, Width, Height, colors.size());
    return true;
}

#ifdef PACKAGE_HAS_GL
//! A headless GL context with an offscreen framebuffer bound, as an app drawing
//! headless makes one with gweni::gweni alone (gweni::app's app::Headless, which
//! app.cpp draws through, makes it for an app that links it):
//! surfaceless EGL natively, WebGL 2 on the page's #canvas on the web
class GlContext
{
public:
    ~GlContext()
    {
        if(m_fbo)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glDeleteFramebuffers(1, &m_fbo);
            glDeleteRenderbuffers(1, &m_depth);
            glDeleteTextures(1, &m_color);
        }
#ifdef __EMSCRIPTEN__
        if(m_webgl > 0)
        {
            emscripten_webgl_make_context_current(0);
            emscripten_webgl_destroy_context(m_webgl);
        }
#else
        if(m_display == EGL_NO_DISPLAY)
            return;
        eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if(m_context != EGL_NO_CONTEXT)
            eglDestroyContext(m_display, m_context);
        eglTerminate(m_display);
#endif
    }

    bool create(std::string &error)
    {
        if(!createContext(error))
            return false;
        glGenTextures(1, &m_color);
        glBindTexture(GL_TEXTURE_2D, m_color);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, Width, Height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glGenRenderbuffers(1, &m_depth);
        glBindRenderbuffer(GL_RENDERBUFFER, m_depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, Width, Height);
        glGenFramebuffers(1, &m_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_color, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depth);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            error="the offscreen framebuffer is incomplete";
            return false;
        }
        glViewport(0, 0, Width, Height);
        return true;
    }

private:
#ifdef __EMSCRIPTEN__
    bool createContext(std::string &error)
    {
        EmscriptenWebGLContextAttributes attributes;

        emscripten_webgl_init_context_attributes(&attributes);
        attributes.majorVersion=2;
        attributes.minorVersion=0;
        attributes.depth=EM_TRUE;
        attributes.antialias=EM_FALSE;
        // SwiftShader, a CPU rasteriser, is what the test's browser has
        attributes.failIfMajorPerformanceCaveat=EM_FALSE;
        attributes.enableExtensionsByDefault=EM_TRUE;
        m_webgl=emscripten_webgl_create_context("#canvas", &attributes);
        if(m_webgl <= 0 || emscripten_webgl_make_context_current(m_webgl) != EMSCRIPTEN_RESULT_SUCCESS)
        {
            error="no WebGL 2 context on #canvas";
            return false;
        }
        // the page's runner (tests/web/run.mjs) checks the context it made
        EM_ASM({
            if(Module['gweniWebGLContext'])
                Module['gweniWebGLContext'](GLctx);
        });
        return true;
    }

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE m_webgl=0;
#else
    bool createContext(std::string &error)
    {
        m_display=eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
        if(m_display == EGL_NO_DISPLAY || !eglInitialize(m_display, nullptr, nullptr))
        {
            m_display=EGL_NO_DISPLAY;
            error="no surfaceless EGL display";
            return false;
        }
#ifdef GWENI_GL_ES
        const EGLint renderableType=EGL_OPENGL_ES3_BIT;
        const EGLenum api=EGL_OPENGL_ES_API;
        const EGLint contextAttribs[]={EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 0, EGL_NONE};
#else
        const EGLint renderableType=EGL_OPENGL_BIT;
        const EGLenum api=EGL_OPENGL_API;
        const EGLint contextAttribs[]={EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3,
            EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE};
#endif
        const EGLint configAttribs[]={EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, renderableType,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
        EGLConfig config;
        EGLint configCount=0;

        if(!eglChooseConfig(m_display, configAttribs, &config, 1, &configCount) || configCount == 0)
        {
            error="no usable EGL config";
            return false;
        }
        if(!eglBindAPI(api))
        {
            error="eglBindAPI failed";
            return false;
        }
        m_context=eglCreateContext(m_display, config, EGL_NO_CONTEXT, contextAttribs);
        if(m_context == EGL_NO_CONTEXT || !eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, m_context))
        {
            error="could not make an EGL context current";
            return false;
        }
#ifndef GWENI_GL_ES
        glewExperimental=GL_TRUE;
        const GLenum status=glewInit();
        // vcpkg's glew is GLX-flavoured: on EGL it reports NO_GLX_DISPLAY with
        // every core entry point resolved
        if(status != GLEW_OK && status != GLEW_ERROR_NO_GLX_DISPLAY)
        {
            error="glewInit failed";
            return false;
        }
        glGetError();
#endif
        return true;
    }

    EGLDisplay m_display=EGL_NO_DISPLAY;
    EGLContext m_context=EGL_NO_CONTEXT;
#endif
    GLuint m_color=0;
    GLuint m_depth=0;
    GLuint m_fbo=0;
};

bool runGl()
{
    GlContext context;
    std::string error;

    if(!context.create(error))
        return fail("gl", error);

    platform::RelativeToExecutablePaths paths("resources");
    renderer::OpenGLCore renderer(paths, Rect(Point(0, 0), Point(Width, Height)));

    renderer.init();
    return drawFrame(renderer, "gl");
}
#endif//PACKAGE_HAS_GL

#ifdef GWENI_HAS_VULKAN
bool runVulkan()
{
    renderer::VulkanDevice device;
    renderer::VulkanDeviceOptions options;
    std::string error;
    const char *validation=std::getenv("GWENI_VULKAN_VALIDATION");

    options.applicationName="package_consumer";
    options.validation=(validation && std::strcmp(validation, "1") == 0);
    if(!renderer::createVulkanDevice(device, options, error))
        return fail("vulkan", error);

    bool result=false;
    {
        renderer::VulkanTarget target(device);

        if(target.create(Width, Height))
        {
            platform::RelativeToExecutablePaths paths("resources");
            renderer::Vulkan renderer(paths, Rect(Point(0, 0), Point(Width, Height)), device, target);

            renderer.init();
            result=drawFrame(renderer, "vulkan");
            if(result && renderer.deviceError())
                result=fail("vulkan", "the device reported an error");
        }
        else
            result=fail("vulkan", "could not make the Vulkan target");
    }
    renderer::destroyVulkanDevice(device);
    return result;
}
#endif//GWENI_HAS_VULKAN

}//namespace

int main()
{
    int renderers=0;
    bool ok=true;

    // the consumer's own control, theme entries and renderers, before any skin
    // or control is made
    acme::registerMyGauge();
    skin::textured::replaceRenderer<ReplacementButton>();

#ifdef __EMSCRIPTEN__
    const int exported=EM_ASM_INT({
        return (typeof Module['_gweni_platform_url_changed'] === 'function' ? 1 : 0)
            + (typeof Module['_gweni_lazy_face_arrived'] === 'function' ? 2 : 0);
    });
    if(!(exported&1))
        ok=fail("web", "Module._gweni_platform_url_changed is missing: the page's popstate cannot reach gweni");
    if(!(exported&2))
        ok=fail("web", "Module._gweni_lazy_face_arrived is missing: a lazy face's fetch cannot reach gweni");
#endif

#ifdef PACKAGE_HAS_GL
    ++renderers;
    ok=runGl() && ok;
#endif
#ifdef GWENI_HAS_VULKAN
    ++renderers;
    ok=runVulkan() && ok;
#endif
    if(renderers == 0)
    {
        std::fprintf(stderr, "package_consumer: the package has no renderer to draw with\n");
        return EXIT_FAILURE;
    }
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
