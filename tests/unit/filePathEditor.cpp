/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  controls::FilePathEditor on a real Canvas with the real (un-init()'d)
 *  textured skin on a StubRenderer, clicked through input::onMouseClicked
 *  and keyed through input::onKeyEvent with a stepped repeat clock.
 *  Alt+Down and F4 browse once per press, pending or answered immediately,
 *  rearming after release (including Alt first) and a focus loss. Requests
 *  preserve typed edits and arguments, supersede pending replies and do no
 *  drawing by themselves. Disabled/read-only shortcuts are consumed; without
 *  a handler they bubble, and other TextBox keys keep their behavior.
 *  Synchronous handlers may move focus, replace themselves or delete the field.
 *
 *  The browse button: hidden without a browse handler and shown with one,
 *  docked inside the field's padding at its height, no Tab stop, the text
 *  clipped left of it while it shows (and at the bounds when it is hidden);
 *  disabled with the field and while it is read-only, when a click asks
 *  nothing and a pending reply is dropped. A click asking the handler with
 *  the field's text, mode and filters, as values a reply or a change of the
 *  filters in the call leaves as they were. The reply-by-id rule: a reply at once
 *  and one later each set the path and commit it (onEdit Begin, Update,
 *  Commit, one onTextChanged); a reply for a field deleted meanwhile, a
 *  second reply, one superseded by a later browse() or by a new handler, and
 *  an empty one (cancelled) change nothing and fire nothing; the path already
 *  shown fires nothing; a reply while typing is the Update and Commit of that
 *  edit; an undo gives the text before the reply back; a mixed field takes
 *  the reply as its value. The validators: setValidator's run on a reply and
 *  its message shown and cleared by the next; checkExists() in each mode on a
 *  scratch file and folder (natively; every path passes in the web tree), and
 *  setExistsValidation() following setMode() and showing and clearing its
 *  message on the focus leaving. Drag and drop through the input handler: a
 *  path package (setPathPackage) over the field draws it in the drop target
 *  look until the drag leaves it, and dropped on it sets the path and commits
 *  it, the look gone, the source Button not left pressed; a package of
 *  another name, one with no text, and any package over a disabled or
 *  read-only field are not taken (no look, no drop, the text kept). The drag
 *  core takes the press from a Button only for a drag that starts: a tab of a
 *  TabControl that allows no reorder, pressed and moved 6 units before its
 *  release on it, starts no drag and is selected, not left pressed.
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/filePathEditor.h>
#include <gweni/controls/tabControl.h>
#include <gweni/dragAndDrop.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <cstdio>
#include <string>
#include <vector>

#if !defined(__EMSCRIPTEN__)
#include <gweni/utils/filesystem.h>
#endif

using namespace gweni;
using controls::EditPhase;
using controls::FilePathEditor;

namespace
{

//! Records onEdit's phases and onTextChanged's calls.
struct Recorder: public event::Handler
{
    std::vector<EditPhase> phases;
    int textChanges=0;

    void edit(event::Info info) { phases.push_back(static_cast<EditPhase>(info.integer)); }
    void textChanged(event::Info) { ++textChanges; }

    void clear()
    {
        phases.clear();
        textChanges=0;
    }
};

const std::vector<EditPhase> wholeEdit{EditPhase::Begin, EditPhase::Update, EditPhase::Commit};

//! The browse requests the handler was given.
struct Request
{
    String current;
    FilePathEditor::Mode mode;
    std::vector<FilePathEditor::Filter> filters;
    FilePathEditor::BrowseReply reply;
};

struct Scene
{
    test::StubRenderer renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    FilePathEditor *field=nullptr;
    Recorder events;
    std::vector<Request> requests;
    double clock=10.0;

    Scene()
    {
        // a second apart per press, so two presses are never a double click
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
        field=newField();
        frame();
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        // the hovered control, the focus and the button state are process-global
        for(int key : {keys::Down, keys::F4, keys::Alt, keys::Up, keys::Return, keys::Escape})
            input::onKeyEvent(canvas, key, false);
        input::onMouseClicked(canvas, 0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    FilePathEditor *newField()
    {
        FilePathEditor *made=canvas->newChild<FilePathEditor>();

        made->setPos(20, 20);
        made->setWidth(300);
        made->asValueEditor()->onEdit.add(&events, &Recorder::edit);
        made->onTextChangedCaller.add(&events, &Recorder::textChanged);
        return made;
    }

    //! Keeps each request for a later reply.
    void keepRequests(FilePathEditor *on=nullptr)
    {
        (on?on:field)->setBrowseHandler([this](const String &current, FilePathEditor::Mode mode,
            const std::vector<FilePathEditor::Filter> &filters, FilePathEditor::BrowseReply reply) {
            requests.push_back({current, mode, filters, std::move(reply)});
        });
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void key(int code)
    {
        input::onKeyEvent(canvas, code, true);
        input::onKeyEvent(canvas, code, false);
        frame();
    }

    void altDown()
    {
        input::onKeyEvent(canvas, keys::Alt, true);
        key(keys::Down);
        input::onKeyEvent(canvas, keys::Alt, false);
    }

    void shortcut(int code)
    {
        if(code == keys::Down)
            altDown();
        else
            key(code);
    }

    void hold(int code, bool down)
    {
        if(code == keys::Down && down)
            input::onKeyEvent(canvas, keys::Alt, true);
        input::onKeyEvent(canvas, code, down);
        if(code == keys::Down && !down)
            input::onKeyEvent(canvas, keys::Alt, false);
    }

    void repeats()
    {
        // Cross the initial 0.3 s delay, then several 30 ms intervals.
        clock+=0.31;
        frame();
        for(int i=0; i < 5; ++i)
        {
            clock+=0.031;
            frame();
        }
    }

    //! \p control's centre on the canvas.
    static Point centre(controls::Base *control)
    {
        return control->localPosToCanvas(Point(control->getWidth()/2, control->getHeight()/2));
    }

    void move(Point to)
    {
        canvas->inputMouseMoved(to.x, to.y, 0, 0);
        frame();
    }

    //! Presses on \p source and moves 6 units right, past the 5 a drag needs.
    void startDrag(controls::Base *source)
    {
        const Point from=centre(source);

        clock+=1.0;
        move(from);
        input::onMouseClicked(canvas, 0, true);
        frame();
        move(Point(from.x+6, from.y));
    }

    void release()
    {
        input::onMouseClicked(canvas, 0, false);
        frame();
    }

    void clickOn(controls::Base *control)
    {
        const Point at=control->localPosToCanvas();

        clock+=1.0;
        canvas->inputMouseMoved(at.x+control->getWidth()/2, at.y+control->getHeight()/2, 0, 0);
        input::onMouseClicked(canvas, 0, true);
        input::onMouseClicked(canvas, 0, false);
        frame();
    }
};

}//namespace

TEST_CASE("FilePathEditor: browse keys preserve typing and arguments until a reply and supersede pending requests")
{
    for(int code : {keys::Down, keys::F4})
    {
        CAPTURE(code);
        Scene scene;
        auto *field=scene.field;
        scene.keepRequests();
        field->setMode(FilePathEditor::Mode::SaveFile);
        field->setFilters({{"Images", {"*.png", "*.jpg"}}});
        field->setText("ab");
        field->focus();
        field->moveCaretToend();
        scene.events.clear();
        scene.canvas->inputCharacter('c');
        scene.frame();
        scene.frame();

        controls::resetChangeStats();
        scene.shortcut(code);
        REQUIRE(scene.requests.size() == 1);
        CHECK(scene.requests[0].current == "abc");
        CHECK(scene.requests[0].mode == FilePathEditor::Mode::SaveFile);
        CHECK(scene.requests[0].filters == field->getFilters());
        CHECK(scene.events.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update});
        CHECK(field->getText() == "abc");
        CHECK(field->isBrowsing());
        CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);
        CHECK(scene.renderer.frameStats().textSlotsWritten == 0);
        CHECK(scene.canvas->getLayoutStats().passes == 0);
        CHECK(controls::getChangeStats().controls == 0);

        scene.shortcut(code);
        REQUIRE(scene.requests.size() == 2);
        scene.requests[0].reply("/obsolete.png");
        CHECK(field->getText() == "abc");
        scene.requests[1].reply("/chosen.png");
        CHECK(field->getText() == "/chosen.png");
        CHECK(scene.events.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update,
            EditPhase::Update, EditPhase::Commit});
        CHECK(scene.events.textChanges == 2);
        CHECK_FALSE(field->asValueEditor()->isEditing());
        CHECK_FALSE(field->isBrowsing());
        CHECK(field->undo());
        CHECK(field->getText() == "abc");
    }
}

TEST_CASE("FilePathEditor: held browse keys ask once pending or immediately answered and rearm on release or focus loss")
{
    for(int code : {keys::Down, keys::F4})
    for(bool immediate : {false, true})
    {
        CAPTURE(code);
        CAPTURE(immediate);
        Scene scene;
        auto *field=scene.field;
        field->setBrowseHandler([&](const String &current, FilePathEditor::Mode mode,
            const std::vector<FilePathEditor::Filter> &filters, FilePathEditor::BrowseReply reply) {
            scene.requests.push_back({current, mode, filters, reply});
            if(immediate)
            {
                if(scene.requests.size() == 1)
                {
                    CHECK(current == "oldx");
                    CHECK(scene.events.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update});
                }
                reply("picked"+std::to_string(scene.requests.size()));
            }
        });
        field->setText("old");
        field->focus();
        field->moveCaretToend();
        scene.frame();
        scene.events.clear();
        if(immediate)
            scene.canvas->inputCharacter('x');
        scene.hold(code, true);
        REQUIRE(scene.requests.size() == 1);
        if(immediate)
            CHECK(scene.events.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update,
                EditPhase::Update, EditPhase::Commit});
        scene.repeats();
        CHECK(scene.requests.size() == 1);
        // Down's release must clear its latch even after Alt has gone up.
        input::onKeyEvent(scene.canvas, keys::Alt, false);
        scene.hold(code, false);
        scene.hold(code, true);
        CHECK(scene.requests.size() == 2);
        scene.repeats();
        CHECK(scene.requests.size() == 2);

        auto *other=scene.newField();
        other->setPos(20, 100);
        other->focus();
        scene.frame(); // clears the dispatcher's state after the focus moved
        scene.hold(code, false); // release can be discarded by the dispatcher
        field->focus();
        scene.frame();
        scene.hold(code, true);
        CHECK(scene.requests.size() == 3);
        scene.repeats();
        CHECK(scene.requests.size() == 3);
        scene.hold(code, false);
    }
}

TEST_CASE("FilePathEditor: browse key hooks consume read-only and disabled requests without asking")
{
    Scene scene;
    auto *field=scene.field;
    scene.keepRequests();
    field->focus();
    field->asValueEditor()->setReadOnly(true);
    scene.frame();
    CHECK(field->getButton()->isDisabled());
    CHECK(input::onKeyEvent(scene.canvas, keys::F4, true));
    scene.key(keys::F4);
    input::onKeyEvent(scene.canvas, keys::Alt, true);
    CHECK(input::onKeyEvent(scene.canvas, keys::Down, true));
    scene.key(keys::Down);
    input::onKeyEvent(scene.canvas, keys::Alt, false);
    field->asValueEditor()->setReadOnly(false);
    field->setDisabled(true);
    scene.frame();
    CHECK(field->getButton()->isDisabled());
    CHECK(field->onKeyF4(true));
    CHECK(field->onKeyF4(false));
    input::onKeyEvent(scene.canvas, keys::Alt, true);
    CHECK(field->onKeyDown(true));
    input::onKeyEvent(scene.canvas, keys::Alt, false);
    CHECK(field->onKeyDown(false));
    CHECK(scene.requests.empty());
    CHECK(scene.events.phases.empty());
}

namespace
{
class KeyParent: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(KeyParent, controls::Base) {}
    GWENI_DRAWS_NOTHING
    std::vector<std::pair<int, bool>> seen;
    bool onKeyDown(bool down) override { seen.emplace_back(keys::Down, down); return true; }
    bool onKeyUp(bool down) override { seen.emplace_back(keys::Up, down); return true; }
    bool onKeyF4(bool down) override { seen.emplace_back(keys::F4, down); return true; }
};
}

TEST_CASE("FilePathEditor: without a handler browse keys bubble and ordinary TextBox keys keep their behavior")
{
    Scene scene;
    auto *parent=scene.canvas->newChild<KeyParent>();
    parent->setBounds(0, 0, 640, 480);
    auto *field=scene.field;
    field->setParent(parent);
    field->focus();
    scene.frame();
    CHECK_FALSE(field->onKeyF4(true));
    input::onKeyEvent(scene.canvas, keys::Alt, true);
    CHECK_FALSE(field->onKeyDown(true));
    input::onKeyEvent(scene.canvas, keys::Alt, false);
    scene.shortcut(keys::F4);
    scene.altDown();
    CHECK(parent->seen == std::vector<std::pair<int, bool>>{{keys::F4, true}, {keys::F4, false},
        {keys::Down, true}, {keys::Down, false}});

    scene.keepRequests();
    parent->seen.clear();
    scene.key(keys::Down);
    scene.key(keys::Up);
    CHECK(parent->seen == std::vector<std::pair<int, bool>>{{keys::Down, true}, {keys::Down, false},
        {keys::Up, true}, {keys::Up, false}});
    field->setEscapeCancelsEdit(true);
    field->setText("old");
    field->moveCaretToend();
    scene.events.clear();
    scene.canvas->inputCharacter('x');
    scene.key(keys::Escape);
    CHECK(field->getText() == "old");
    CHECK(scene.events.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update, EditPhase::Cancel});
    scene.events.clear();
    scene.canvas->inputCharacter('y');
    scene.key(keys::Return);
    CHECK(field->getText() == "oldy");
    CHECK(scene.events.phases == wholeEdit);
    CHECK(scene.requests.empty());
    CHECK_FALSE(field->getButton()->isTabable());
}

TEST_CASE("FilePathEditor: a browse key handler may move focus replace itself or delete the field")
{
    for(int code : {keys::Down, keys::F4})
    {
        CAPTURE(code);
        Scene scene;
        auto *field=scene.field;
        auto *other=scene.newField();
        other->setPos(20, 100);
        int asked=0;
        field->setBrowseHandler([&](const String &, FilePathEditor::Mode,
            const std::vector<FilePathEditor::Filter> &, FilePathEditor::BrowseReply reply) {
            ++asked;
            reply("chosen");
            other->focus();
            field->setBrowseHandler([&](const String &, FilePathEditor::Mode,
                const std::vector<FilePathEditor::Filter> &, FilePathEditor::BrowseReply) {
                ++asked;
                delete field;
                scene.field=nullptr;
            });
        });
        field->focus();
        scene.shortcut(code);
        REQUIRE(asked == 1);
        CHECK(field->getText() == "chosen");
        CHECK(scene.events.phases == wholeEdit);
        CHECK(KeyboardFocus == other);
        field->focus();
        scene.shortcut(code);
        CHECK(asked == 2);
        CHECK(scene.field == nullptr);
    }
}

TEST_CASE("FilePathEditor: the button shows only with a browse handler, inside the field's padding")
{
    Scene scene;
    FilePathEditor *field=scene.field;
    controls::internal::FilePathBrowseButton *button=field->getButton();

    CHECK(button->hidden());
    CHECK_FALSE(field->hasBrowseHandler());

    scene.keepRequests();
    scene.frame();
    CHECK_FALSE(button->hidden());
    CHECK(button->getWidth() == FilePathEditor::ButtonWidth);
    CHECK((button->getDock() == DockPosition::Right));
    CHECK_FALSE(button->isTabable());

    const Padding &padding=field->getPadding();

    CHECK(button->getBounds().x+button->getWidth() == field->getWidth()-padding.right);
    CHECK(button->getBounds().y == padding.top);
    CHECK(button->getBounds().y+button->getHeight() == field->getFieldHeight()-padding.bottom);

    // a path longer than the field is cut left of the button
    field->setText("/a/very/long/path/that/does/not/fit/in/the/field/at/all/so/it/scrolls/under/the/button.png");
    field->focus();
    field->moveCaretToend();
    scene.frame();

    const Rect *clip=field->getChildClipRect(field->getTextControl());

    REQUIRE((clip != nullptr));
    CHECK(clip->x+clip->w == button->getBounds().x);

    // the caret is left of the button, not under it
    CHECK(field->getCaretBounds().x < button->getBounds().x);

    // without a handler, hidden again, and the text cut at the bounds
    field->setBrowseHandler(nullptr);
    scene.frame();
    CHECK(button->hidden());
    clip=field->getChildClipRect(field->getTextControl());
    CHECK(clip->x+clip->w == field->getWidth());
}

TEST_CASE("FilePathEditor: a click asks the handler with the text, the mode and the filters")
{
    Scene scene;
    FilePathEditor *field=scene.field;

    scene.keepRequests();
    field->setMode(FilePathEditor::Mode::SaveFile);
    field->setFilters({{"Images", {"*.png", "*.jpg"}}, {"All files", {"*"}}});
    field->setText("/home/me/shot.png");
    scene.frame();

    scene.clickOn(field->getButton());
    REQUIRE(scene.requests.size() == 1);
    CHECK(scene.requests[0].current == "/home/me/shot.png");
    CHECK((scene.requests[0].mode == FilePathEditor::Mode::SaveFile));
    CHECK(scene.requests[0].filters == field->getFilters());
    CHECK(field->isBrowsing());
    // asking is no edit
    CHECK(scene.events.phases.empty());
}

TEST_CASE("FilePathEditor: a reply at once sets the path and commits it")
{
    Scene scene;
    FilePathEditor *field=scene.field;
    int asked=0;

    field->setBrowseHandler([&](const String &, FilePathEditor::Mode, const std::vector<FilePathEditor::Filter> &,
        FilePathEditor::BrowseReply reply) {
        ++asked;
        reply("/data/scene.json");
    });
    scene.frame();
    scene.events.clear();

    scene.clickOn(field->getButton());
    CHECK(asked == 1);
    CHECK(field->getText() == "/data/scene.json");
    CHECK(field->asValueEditor()->valueText() == "/data/scene.json");
    CHECK(scene.events.phases == wholeEdit);
    CHECK(scene.events.textChanges == 1);
    CHECK_FALSE(field->asValueEditor()->isEditing());
    CHECK_FALSE(field->isBrowsing());

    // the path already shown changes nothing and fires nothing
    scene.events.clear();
    scene.clickOn(field->getButton());
    CHECK(asked == 2);
    CHECK(scene.events.phases.empty());
    CHECK(scene.events.textChanges == 0);
}

TEST_CASE("FilePathEditor: the handler gets the text and filters as they were, whatever it does to the field")
{
    Scene scene;
    FilePathEditor *field=scene.field;
    String after;
    size_t filtersAfter=0;

    field->setFilters({{"Images", {"*.png"}}});
    field->setText("/old/path.png");
    field->setBrowseHandler([&](const String &current, FilePathEditor::Mode,
        const std::vector<FilePathEditor::Filter> &filters, FilePathEditor::BrowseReply reply) {
        // a reply at once, then the app changing the filters, in the call
        reply("/new/path.png");
        field->setFilters({});
        after=current;
        filtersAfter=filters.size();
    });
    scene.frame();

    scene.clickOn(field->getButton());
    CHECK(field->getText() == "/new/path.png");
    CHECK(after == "/old/path.png");
    CHECK(filtersAfter == 1);
}

TEST_CASE("FilePathEditor: a later reply sets the path, and a second, a superseded or an empty one does nothing")
{
    Scene scene;
    FilePathEditor *field=scene.field;

    scene.keepRequests();
    field->setText("old.txt");
    scene.frame();
    scene.events.clear();

    field->browse();
    REQUIRE(scene.requests.size() == 1);
    scene.frame();
    scene.frame();
    CHECK(field->getText() == "old.txt");

    scene.requests[0].reply("/later/new.txt");
    CHECK(field->getText() == "/later/new.txt");
    CHECK(scene.events.phases == wholeEdit);
    CHECK(scene.events.textChanges == 1);

    // a second reply to the same request
    scene.events.clear();
    scene.requests[0].reply("/again.txt");
    CHECK(field->getText() == "/later/new.txt");
    CHECK(scene.events.phases.empty());

    // a request superseded by a later browse()
    field->browse();
    field->browse();
    REQUIRE(scene.requests.size() == 3);
    scene.requests[1].reply("/superseded.txt");
    CHECK(field->getText() == "/later/new.txt");
    CHECK(field->isBrowsing());
    scene.requests[2].reply("/latest.txt");
    CHECK(field->getText() == "/latest.txt");

    // one superseded by a new handler
    scene.events.clear();
    field->browse();
    REQUIRE(scene.requests.size() == 4);
    scene.keepRequests();
    CHECK_FALSE(field->isBrowsing());
    scene.requests[3].reply("/old-handler.txt");
    CHECK(field->getText() == "/latest.txt");

    // an empty reply is a cancelled dialog: it ends the request, nothing else
    field->browse();
    REQUIRE(scene.requests.size() == 5);
    scene.requests[4].reply("");
    CHECK(field->getText() == "/latest.txt");
    CHECK_FALSE(field->isBrowsing());
    CHECK(scene.events.phases.empty());
    CHECK(scene.events.textChanges == 0);
}

TEST_CASE("FilePathEditor: a reply for a field deleted meanwhile does nothing")
{
    Scene scene;
    FilePathEditor *field=scene.field;
    FilePathEditor *other=scene.newField();

    scene.keepRequests();
    scene.keepRequests(other);
    scene.frame();

    field->browse();
    REQUIRE(scene.requests.size() == 1);
    delete field;
    scene.field=nullptr;
    scene.frame();
    scene.events.clear();

    // the other field, with a request of its own, takes nothing of it
    other->browse();
    REQUIRE(scene.requests.size() == 2);
    scene.requests[0].reply("/for/the/deleted.txt");
    CHECK(other->getText().empty());
    CHECK(scene.events.phases.empty());
    CHECK(other->isBrowsing());

    scene.requests[1].reply("/for/the/other.txt");
    CHECK(other->getText() == "/for/the/other.txt");
}

TEST_CASE("FilePathEditor: disabled or read-only, the button is disabled and a pending reply dropped")
{
    Scene scene;
    FilePathEditor *field=scene.field;
    controls::internal::FilePathBrowseButton *button=field->getButton();

    scene.keepRequests();
    scene.frame();

    field->browse();
    REQUIRE(scene.requests.size() == 1);
    field->setDisabled(true);
    scene.frame();
    CHECK(button->isDisabled());
    CHECK_FALSE(field->isBrowsing());
    scene.requests[0].reply("/disabled.txt");
    CHECK(field->getText().empty());
    field->browse();
    scene.clickOn(button);
    CHECK(scene.requests.size() == 1);

    field->setDisabled(false);
    CHECK_FALSE(button->isDisabled());

    field->browse();
    REQUIRE(scene.requests.size() == 2);
    field->asValueEditor()->setReadOnly(true);
    CHECK(button->isDisabled());
    scene.requests[1].reply("/read-only.txt");
    CHECK(field->getText().empty());
    field->browse();
    CHECK(scene.requests.size() == 2);

    field->asValueEditor()->setReadOnly(false);
    CHECK_FALSE(button->isDisabled());
    CHECK(scene.events.phases.empty());
}

TEST_CASE("FilePathEditor: a reply while typing commits that edit, and undo gives the text back")
{
    Scene scene;
    FilePathEditor *field=scene.field;

    scene.keepRequests();
    field->setText("ab");
    scene.frame();
    scene.events.clear();

    field->focus();
    field->moveCaretToend();
    scene.canvas->inputCharacter('c');
    CHECK(field->getText() == "abc");
    CHECK(scene.events.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update});

    field->browse();
    REQUIRE(scene.requests.size() == 1);
    scene.requests[0].reply("/picked.txt");
    CHECK(field->getText() == "/picked.txt");
    CHECK(scene.events.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update,
        EditPhase::Update, EditPhase::Commit});

    // the reply is an undo step of its own
    CHECK(field->undo());
    CHECK(field->getText() == "abc");
}

TEST_CASE("FilePathEditor: a mixed field takes the reply as its value")
{
    Scene scene;
    FilePathEditor *field=scene.field;

    scene.keepRequests();
    field->setText("/beneath.txt");
    field->asValueEditor()->setMixed(true);
    scene.frame();
    scene.events.clear();
    CHECK(field->getText().empty());

    // even the path beneath: the user gave the field a value
    field->browse();
    REQUIRE(scene.requests.size() == 1);
    scene.requests[0].reply("/beneath.txt");
    CHECK_FALSE(field->asValueEditor()->isMixed());
    CHECK(field->getText() == "/beneath.txt");
    CHECK(scene.events.phases == wholeEdit);
}

TEST_CASE("FilePathEditor: the validator runs on a reply, its message shown and cleared")
{
    Scene scene;
    FilePathEditor *field=scene.field;

    scene.keepRequests();
    field->setValidator([](const String &text) {
        return (text.size() > 4 && text.compare(text.size()-4, 4, ".png") == 0)?String():String("Not a PNG");
    });
    scene.frame();

    field->browse();
    scene.requests.back().reply("/a/b.jpg");
    CHECK(field->getError() == "Not a PNG");
    scene.frame();
    REQUIRE(field->getMessageText() != nullptr);
    CHECK(field->getMessageText()->visible());

    field->browse();
    scene.requests.back().reply("/a/b.png");
    CHECK_FALSE(field->hasError());
}

TEST_CASE("FilePathEditor: a path package dragged over the field highlights it, and its drop sets the path")
{
    Scene scene;
    FilePathEditor *field=scene.field;
    controls::Button *source=scene.canvas->newChild<controls::Button>();

    source->setBounds(20, 200, 120, 24);
    FilePathEditor::setPathPackage(source, "/dragged/texture.png");
    field->setText("/before.png");
    scene.frame();
    scene.events.clear();

    REQUIRE(source->dragAndDrop_draggable());

    scene.startDrag(source);
    REQUIRE(draganddrop::isDragging());
    CHECK_FALSE(field->isDropHighlighted());
    // the drag took the press from the source Button: it is no longer pressed
    CHECK_FALSE(source->isDepressed());

    scene.move(Scene::centre(field));
    CHECK((draganddrop::HoveredControl == field));
    CHECK(field->isDropHighlighted());

    // off it the look goes, back on it comes back
    scene.move(Point(400, 400));
    CHECK_FALSE(field->isDropHighlighted());
    scene.move(Scene::centre(field));
    CHECK(field->isDropHighlighted());
    // hovering is no edit
    CHECK(scene.events.phases.empty());

    scene.release();
    CHECK_FALSE(draganddrop::isDragging());
    CHECK_FALSE(field->isDropHighlighted());
    CHECK(field->getText() == "/dragged/texture.png");
    CHECK(scene.events.phases == wholeEdit);
    CHECK(scene.events.textChanges == 1);
    // the source stays where it was: the field takes the path, not the control
    CHECK((source->getParent() == scene.canvas));
    // and is not left looking pressed, its release having gone nowhere
    CHECK_FALSE(source->isDepressed());
}

// The drag core takes the press from a Button only for a drag that starts: a
// tab of a TabControl that allows no reorder offers a package but refuses the
// drag, and a click on it that moves a few units before its release must still
// select it (the press is left to the tab).
TEST_CASE("FilePathEditor: a refused control drag leaves the press to its Button, so a tab clicked with a wobble is selected")
{
    Scene scene;
    controls::TabControl *tabs=scene.canvas->newChild<controls::TabControl>();
    tabs->setPos(20, 100);
    tabs->setSize(400, 200);
    tabs->addPage("First");
    controls::TabButton *second=tabs->addPage("Second tab here");
    scene.frame();
    scene.frame();
    REQUIRE(tabs->getCurrentButton() != second);

    const Point from=Scene::centre(second);
    scene.clock+=1.0;
    scene.move(from);
    input::onMouseClicked(scene.canvas, 0, true);
    scene.frame();
    // 6 units: past the drag threshold, still on the tab
    scene.move(Point(from.x+6, from.y));
    CHECK((gweni::HoveredControl == second));
    CHECK(gweni::draganddrop::CurrentPackage == nullptr);
    scene.release();
    CHECK((tabs->getCurrentButton() == second));
    CHECK_FALSE(second->isDepressed());
}

TEST_CASE("FilePathEditor: another package, an empty path or a field taking no edit is no drop target")
{
    Scene scene;
    FilePathEditor *field=scene.field;
    controls::Button *source=scene.canvas->newChild<controls::Button>();

    source->setBounds(20, 200, 120, 24);
    field->setText("/kept.png");
    scene.frame();
    scene.events.clear();

    auto tryDrop=[&]() {
        scene.startDrag(source);
        scene.move(Scene::centre(field));

        const bool highlighted=field->isDropHighlighted();
        const bool target=(draganddrop::HoveredControl == field);

        scene.release();
        return highlighted || target;
    };

    // another name
    source->dragAndDrop_setPackage(true, "gweni.other");
    source->dragAndDrop_getPackage(0, 0)->text="/other.png";
    CHECK_FALSE(tryDrop());

    // no path
    FilePathEditor::setPathPackage(source, "");
    CHECK_FALSE(tryDrop());

    FilePathEditor::setPathPackage(source, "/new.png");
    field->setDisabled(true);
    scene.frame();
    CHECK_FALSE(tryDrop());
    field->setDisabled(false);

    field->asValueEditor()->setReadOnly(true);
    scene.frame();
    CHECK_FALSE(tryDrop());
    field->asValueEditor()->setReadOnly(false);

    CHECK(field->getText() == "/kept.png");
    CHECK(scene.events.phases.empty());

    // and with nothing in the way, it is taken
    CHECK(tryDrop());
    CHECK(field->getText() == "/new.png");
}

#if !defined(__EMSCRIPTEN__)

namespace
{

//! A scratch folder holding a file, removed with it.
struct Scratch
{
    fs::path dir;
    fs::path file;

    Scratch()
    {
        dir=fs::temp_directory_path()/("gweni-filepath-"+std::to_string(reinterpret_cast<uintptr_t>(this)));
        fs::create_directories(dir);
        file=dir/"file.txt";
        FILE *out=fopen(file.string().c_str(), "wb");

        if(out)
        {
            fputs("x", out);
            fclose(out);
        }
    }

    ~Scratch()
    {
        std::error_code error;

        fs::remove_all(dir, error);
    }
};

}//namespace

TEST_CASE("FilePathEditor: checkExists in each mode")
{
    using Mode=FilePathEditor::Mode;
    Scratch scratch;
    const String dir=scratch.dir.string();
    const String file=scratch.file.string();
    const String missing=(scratch.dir/"missing.txt").string();
    const String missingDir=(scratch.dir/"no"/"such.txt").string();

    REQUIRE(FilePathEditor::existsCheckAvailable());

    // an empty path passes in every mode
    CHECK(FilePathEditor::checkExists("", Mode::OpenFile).empty());
    CHECK(FilePathEditor::checkExists("", Mode::SaveFile).empty());
    CHECK(FilePathEditor::checkExists("", Mode::Folder).empty());

    CHECK(FilePathEditor::checkExists(file, Mode::OpenFile).empty());
    CHECK(FilePathEditor::checkExists(missing, Mode::OpenFile) == "No such file");
    CHECK(FilePathEditor::checkExists(dir, Mode::OpenFile) == "Is a folder");

    CHECK(FilePathEditor::checkExists(dir, Mode::Folder).empty());
    CHECK(FilePathEditor::checkExists(missing, Mode::Folder) == "No such folder");
    CHECK(FilePathEditor::checkExists(file, Mode::Folder) == "Not a folder");

    CHECK(FilePathEditor::checkExists(missing, Mode::SaveFile).empty());
    CHECK(FilePathEditor::checkExists(file, Mode::SaveFile).empty());
    CHECK(FilePathEditor::checkExists("relative.txt", Mode::SaveFile).empty());
    CHECK(FilePathEditor::checkExists(dir, Mode::SaveFile) == "Is a folder");
    CHECK(FilePathEditor::checkExists(missingDir, Mode::SaveFile) == "No such folder");
}

TEST_CASE("FilePathEditor: the exists-validator follows the mode, shown and cleared on the focus leaving")
{
    Scratch scratch;
    Scene scene;
    FilePathEditor *field=scene.field;
    FilePathEditor *other=scene.newField();

    other->setPos(20, 80);
    field->setExistsValidation(true);
    CHECK(field->hasValidator());

    field->setText((scratch.dir/"missing.txt").string());
    field->focus();
    other->focus();
    CHECK(field->getError() == "No such file");

    // the mode is read when it runs
    field->setMode(FilePathEditor::Mode::SaveFile);
    field->focus();
    other->focus();
    CHECK_FALSE(field->hasError());

    field->setMode(FilePathEditor::Mode::Folder);
    field->setText(scratch.file.string());
    field->focus();
    other->focus();
    CHECK(field->getError() == "Not a folder");

    field->setText(scratch.dir.string());
    field->focus();
    other->focus();
    CHECK_FALSE(field->hasError());

    field->setExistsValidation(false);
    CHECK_FALSE(field->hasValidator());
}

#else

TEST_CASE("FilePathEditor: without a file system every path passes")
{
    CHECK_FALSE(FilePathEditor::existsCheckAvailable());
    CHECK(FilePathEditor::checkExists("/no/such/file", FilePathEditor::Mode::OpenFile).empty());
    CHECK(FilePathEditor::checkExists("/no/such/folder", FilePathEditor::Mode::Folder).empty());
}

#endif
