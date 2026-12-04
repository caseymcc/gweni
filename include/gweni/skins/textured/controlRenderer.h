/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

//! What a textured-skin renderer needs, for gweni's own renderers and for an
//! app's (docs/customControls.md): the renderer bases, the registry the skin
//! looks a control's renderer up in, DrawnOpacity and (themeEntries.h) an
//! app's own theme entries. An app's renderer
//! includes this and tokyoNight.h, not texturedControls.h.

#ifndef _gweni_skins_textured_controlRenderer_h_
#define _gweni_skins_textured_controlRenderer_h_

#include <gweni/export.h>
#include <gweni/platforms/baseRender.h>
#include <gweni/skin.h>
#include <gweni/skins/textured/themeEntries.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace gweni
{
namespace skin
{
namespace textured
{

class TexturedSkin;

//! Anchor symbol of texturedControls.cpp, whose renderers register themselves
//! from static initializers: gweni is a static library, so that object is
//! linked (and its initializers run) only if something references it.
//! TexturedSkin's constructor calls it.
GWENI_EXPORT void registerTexturedRenderers();

typedef std::unique_ptr<Control> (*ControlFactoryFunc)(TexturedSkin *);

//! The process-global registry of textured renderers by type name
//! (docs/customControls.md -> "Registering a renderer"). Every renderer a
//! ControlRegister makes registers itself from a static initializer; an app's
//! renderers are registered explicitly at start-up, after every static
//! initializer, through registerRenderer() and replaceRenderer().
class GWENI_EXPORT ControlFactory
{
public:
    //! A new renderer for \p typeName, or null when none is registered.
    static std::unique_ptr<Control> create(TexturedSkin *skin, const std::string &typeName);

    //! The static registration of \p _Class (ControlRegister's): a name
    //! already taken by another renderer is a duplicate, reported and
    //! recorded, and the renderer registered first keeps it.
    template<typename _Class> static const std::string registerControl()
    {
        std::string name{_Class::name.data(), _Class::name.size()};

        add(name, &_Class::create);
        return name;
    }

    //! Adds \p func under \p name. A name another renderer has is a
    //! duplicate: reported once on stderr (`gweni: two renderers named
    //! <name>`), recorded in duplicateRenderers(), the first one kept; the
    //! same \p func again changes nothing. Returns whether \p func is the
    //! name's renderer now.
    static bool add(const std::string &name, ControlFactoryFunc func);
    //! Makes \p func the renderer under \p name, on purpose. A name with no
    //! renderer is reported and recorded in unknownRendererReplacements()
    //! (\p func still takes it); a name whose renderer was handed to a control
    //! already is reported and recorded in lateRendererReplacements(): the
    //! controls made before keep the old renderer, the later ones get \p func.
    static void replace(const std::string &name, ControlFactoryFunc func);
};

//! The names a second renderer was registered under (each once, in order).
GWENI_EXPORT std::vector<std::string> duplicateRenderers();
//! The names replaceRenderer() was given that had no renderer.
GWENI_EXPORT std::vector<std::string> unknownRendererReplacements();
//! The names replaceRenderer() replaced after their renderer was handed out.
GWENI_EXPORT std::vector<std::string> lateRendererReplacements();

//! The base of a renderer \p _Class, which does not register itself: it has
//! `static constexpr std::string_view name` (the control type it draws) and
//! `static void staticInit(TexturedSkin *)`, run once before the first one
//! is made.
template<typename _Class>
class ControlRenderer:public Control
{
public:
    static std::unique_ptr<Control> create(TexturedSkin *skin)
    {
        if(!m_staticInit)
        {
            _Class::staticInit(skin);
            m_staticInit=true;
        }

        return std::unique_ptr<Control>(new _Class);
    }

    std::string getTypeName() override { return std::string(_Class::name.data(), _Class::name.size()); }

    // Most textured renderers paint one SDF surface (tokyonight::paintSurface,
    // which writes ids[0] only), so one slot is the default; a renderer that
    // draws more (an overlay icon, a fill) or nothing overrides it.
    size_t requiredPrimitives() override { return 1; }

    static bool isStaticInit() { return m_staticInit; }

protected:
    inline static bool m_staticInit=false;
};

template<typename T, T> struct forceInit{ };

//! A renderer that registers itself under `_Class::name` from a static
//! initializer, what gweni's own renderers use.
template<typename _Class>
class ControlRegister:public ControlRenderer<_Class>
{
public:
    ControlRegister() { static_assert(&m_typeName==&m_typeName); }

    std::string getTypeName() override { return m_typeName; }

private:
    static std::string m_typeName;
    static forceInit<std::string &,m_typeName> m_forceTypeName;//force m_typeName to be generated
};

template<typename _Class> std::string ControlRegister<_Class>::m_typeName=\
ControlFactory::registerControl<_Class>();
template<typename _Class> forceInit<std::string &,ControlRegister<_Class>::m_typeName> ControlRegister<_Class>::m_forceTypeName;

//! Registers renderer \p R (a ControlRenderer<R>) under `R::name`, at
//! start-up, before any control of that type is made: a name already taken
//! is a reported duplicate (ControlFactory::add) and keeps its renderer. The
//! call is also what links \p R's object file and gweni's own renderers in.
template<typename R> void registerRenderer()
{
    registerTexturedRenderers();
    ControlFactory::add(std::string(R::name.data(), R::name.size()), &R::create);
}

//! Makes renderer \p R (a ControlRenderer<R>) the one under `R::name`, on
//! purpose, gweni's own included (ControlFactory::replace). The last replace
//! wins whatever the link order. Replace before building any control.
template<typename R> void replaceRenderer()
{
    registerTexturedRenderers();
    ControlFactory::replace(std::string(R::name.data(), R::name.size()), &R::create);
}

//! The opacity levels a skin Control's slots were last drawn at
//! (docs/architecture.md -> "Control opacity"). A Control that keeps what it
//! drew and draws again only what changed holds one, and draws every slot
//! again when moved() says its control is drawn at other levels now: a level
//! change marks its control StateChange_Background|StateChange_Text, which by
//! itself would redraw only what its own look says changed.
struct DrawnOpacity
{
    float surface=1.0f;
    float text=1.0f;

    //! Whether \p renderer's levels (the control's, as the drain set them)
    //! are not the ones last drawn at; takes them.
    bool moved(const renderer::Base *renderer)
    {
        const bool changed=(surface != renderer->surfaceOpacity()) || (text != renderer->textOpacity());

        surface=renderer->surfaceOpacity();
        text=renderer->textOpacity();
        return changed;
    }
};

}//namespace textured
}//namespace skin
}//namespace gweni

#endif//_gweni_skins_textured_controlRenderer_h_
