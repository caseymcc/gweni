/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_collapsiblePanel_h_
#define _gweni_controls_collapsiblePanel_h_

#include <gweni/controls/button.h>
#include <gweni/controls/lazyPage.h>

namespace gweni
{
namespace controls
{

class CollapsiblePanel;

namespace internal
{

//! A CollapsiblePanel's header: a flat band across the panel holding the
//! chevron (drawn by its renderer in the left text padding, ChevronColumn
//! wide, pointing right while collapsed and down while expanded) and the
//! title (its Button text). A click on it, or Space or Return on their
//! release while it has the keyboard focus (it is a Tab stop), toggles the
//! panel as the user's toggle. Disabled, it takes no mouse, keys or focus.
class GWENI_EXPORT CollapsiblePanelHeader: public Button
{
public:

    GWENI_CONTROL(CollapsiblePanelHeader, Button);

public:

    //! The chevron's column at the header's left, in units.
    static constexpr int ChevronColumn=20;
    //! The header's least height, in units.
    static constexpr int MinHeight=24;

    CollapsiblePanel *getPanel() const;
    //! Whether the panel it heads is expanded (the chevron's direction).
    bool isExpanded() const;

    void onPress(event::Info info) override;
    bool onKeySpace(bool down) override;
    bool onKeyReturn(bool down) override;
    void acceleratePressed() override;
    void setDisabled(bool disabled) override;

    //! The title in Colors.CollapsiblePanel.Title, TitleDisabled while
    //! disabled: a hover or a press repaints the band, not the glyphs.
    void updateColors() override;

    void calculateSize(skin::Base *skin, Dim dim) override;
};

//! A CollapsiblePanel's content: a LazyPage (built on the panel's first
//! expand when the panel has a builder, a plain container otherwise), hidden
//! while the panel is collapsed. It is the panel's inner panel, so a child
//! made on the panel goes into it.
class GWENI_EXPORT CollapsiblePanelContent: public LazyPage
{
public:

    GWENI_CONTROL(CollapsiblePanelContent, LazyPage);

public:

    GWENI_DRAWS_NOTHING
};

}//namespace internal

//! A headed section of any content that folds away behind its header (an
//! inspector's or a settings page's section; Qt's QToolBox page, imgui's
//! CollapsingHeader with its contents).
//!
//! The header (internal::CollapsiblePanelHeader) is docked Top: a chevron,
//! pointing right while collapsed and down while expanded, and the title
//! (setTitle). The content (getContent(), the panel's inner panel, so
//! panel->newChild<T>() makes a T in it) is docked Top under it and holds any
//! controls; it is hidden while the panel is collapsed. Panels nest: a panel
//! in another's content.
//!
//! The panel is docked Top by default (a column of panels), its preferred
//! height its header's plus, while expanded, its content's: collapsing hides
//! the content, so the pass enters the panel and its ancestors, the header is
//! not laid out again and the siblings below only move; expanding lays the
//! content out.
//!
//! setExpanded() (expanded by default) fires nothing; onExpandedChanged fires
//! once per toggle by the user: a click on the header, Space or Return on the
//! focused header. Disabled (setDisabled), its header takes no input.
class GWENI_EXPORT CollapsiblePanel: public Base
{
public:

    GWENI_CONTROL(CollapsiblePanel, Base);

public:

    //! The header and the content draw; the panel draws nothing of its own.
    GWENI_DRAWS_NOTHING

    void setTitle(const String &title);
    const String &getTitle() const;

    //! Shows or hides the content. Fires nothing, and the current state
    //! marks nothing.
    void setExpanded(bool expanded);
    bool isExpanded() const { return m_expanded; }

    //! The user's toggle: setExpanded(!isExpanded()), then onExpandedChanged
    //! (what the header's click and keys call).
    void toggleByUser();

    internal::CollapsiblePanelHeader *getHeader() const { return m_header; }
    //! Where the content goes (the panel's inner panel).
    internal::CollapsiblePanelContent *getContent() const { return m_content; }

    //! The header's too: a disabled panel takes no toggle from the user.
    void setDisabled(bool disabled) override;

    //! Fired once per toggle by the user (not by setExpanded()), after the
    //! state changed.
    gweni::event::Caller onExpandedChanged;

private:
    internal::CollapsiblePanelHeader *m_header=nullptr;
    internal::CollapsiblePanelContent *m_content=nullptr;
    bool m_expanded=true;
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_collapsiblePanel_h_
