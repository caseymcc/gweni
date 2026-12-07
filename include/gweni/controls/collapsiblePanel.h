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

//! A plain part of a CollapsiblePanel's header that takes no mouse, so a
//! click on it is the header's (the title column) or goes to the buttons it
//! holds (the action row).
class GWENI_EXPORT CollapsiblePanelHeaderPart: public Base
{
public:

    GWENI_CONTROL(CollapsiblePanelHeaderPart, Base);

public:

    GWENI_DRAWS_NOTHING
};

//! A CollapsiblePanel's header: a flat band across the panel holding the
//! chevron (drawn by its renderer in the left padding, ChevronColumn wide,
//! pointing right while collapsed and down while expanded, centred on the
//! title's line), the title column (docked Center: the title Label and, once
//! set, the description Label under it) and, once an action is added, the
//! action row docked Right (each action a Button docked Left in it, Gap
//! apart). A click on the header, or Space or Return on their release while
//! it has the keyboard focus (it is a Tab stop), toggles the panel as the
//! user's toggle; an action takes its own click, which toggles nothing.
//! Disabled, it and its actions take no mouse, keys or focus.
class GWENI_EXPORT CollapsiblePanelHeader: public Button
{
public:

    GWENI_CONTROL(CollapsiblePanelHeader, Button);

public:

    //! The chevron's column at the header's left, in units.
    static constexpr int ChevronColumn=20;
    //! The header's least height, in units.
    static constexpr int MinHeight=24;
    //! Units between the title column and the actions, and between actions.
    static constexpr int Gap=4;

    CollapsiblePanel *getPanel() const;
    //! Whether the panel it heads is expanded (the chevron's direction).
    bool isExpanded() const;

    Label *getTitleLabel() const { return m_title; }
    //! Null until a description is set.
    Label *getDescriptionLabel() const { return m_description; }
    //! Null until an action is added.
    Base *getActions() const { return m_actions; }

    //! The second line under the title; empty hides it.
    void setDescription(const String &text);
    const String &getDescription() const;

    //! A Button docked Left in the action row, after the ones before it:
    //! its text, or with an image name its image (the text then its
    //! tooltip).
    Button *addAction(const String &text, const String &image=String());

    //! The chevron's rect in the header's own units: centred in the
    //! ChevronColumn and on the title's line.
    Rect getChevronRect() const;

    void onPress(event::Info info) override;
    bool onKeySpace(bool down) override;
    bool onKeyReturn(bool down) override;
    void acceleratePressed() override;
    void setDisabled(bool disabled) override;

    //! The title in Colors.CollapsiblePanel.Title and the description in
    //! its Description, both TitleDisabled while disabled: a hover or a
    //! press repaints the band, not the glyphs.
    void updateColors() override;

    void calculateSize(skin::Base *skin, Dim dim) override;

private:
    CollapsiblePanelHeaderPart *m_titles=nullptr;
    Label *m_title=nullptr;
    Label *m_description=nullptr;
    CollapsiblePanelHeaderPart *m_actions=nullptr;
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
//! pointing right while collapsed and down while expanded, the title
//! (setTitle), an optional description line under it (setDescription) and
//! the action buttons at its right (addHeaderAction), each taking its own
//! click without toggling the panel. The content (getContent(), the panel's inner panel, so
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
//!
//! setBuilder() makes the content lazily: the content is a LazyPage, built
//! on the panel's first expand (at once if it is expanded and shown) and,
//! with Release::WhenHidden, released once it has been collapsed or hidden
//! for the release delay (LazyPage's rules).
//!
//! setStateKey() keeps the expansion in the platform's storage
//! (platform::storageGet/storageSet, "expanded" or "collapsed" under the
//! key): set, it takes the stored state (firing nothing), or with none stored
//! writes the current one, and every change of the state after it, the app's
//! or the user's, is written.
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

    //! The header's second line; empty hides it.
    void setDescription(const String &text);
    const String &getDescription() const;

    //! An action button at the header's right (see
    //! internal::CollapsiblePanelHeader::addAction): its click is its own
    //! (onPressCaller) and does not toggle the panel.
    Button *addHeaderAction(const String &text, const String &image=String());

    //! Builds the content on the first expand, through the content's
    //! LazyPage (which the builder is given), with its release options.
    void setBuilder(LazyPage::Callback builder, LazyPage::Options options=LazyPage::Options());

    //! Keeps the expansion under \p key in the platform's storage; an empty
    //! key stops it. A stored state is read at once, firing nothing.
    void setStateKey(const String &key);
    const String &getStateKey() const { return m_stateKey; }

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
    String m_stateKey;
    bool m_expanded=true;
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_collapsiblePanel_h_
