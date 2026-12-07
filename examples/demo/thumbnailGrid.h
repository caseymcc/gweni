/*
 *  Gweni demo
 *  See license in gweni.h
 */
#ifndef _gweni_thumbnailGrid_example_h_
#define _gweni_thumbnailGrid_example_h_

#include <gweni/controls/base.h>
#include <gweni/controls/canvas.h>

#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

namespace gweni
{
class ImageHandle;

namespace controls
{
class Label;
class ThumbnailGrid;
}

//! An asset browser's thumbnails: a ThumbnailGrid of ItemCount generated
//! assets in multiple selection, each image a PNG drawn from its index
//! (makeThumbnail) and delivered some time after the grid asks for it, as a
//! loader would: item i's handle is filled deliveryDelay(i) seconds of the
//! canvas clock after its request (6 to 29 frames' worth), by one canvas
//! timer at the earliest due time, so a scroll shows the placeholders filling
//! in, a frozen clock delivers nothing and an idle window sleeps until the
//! next one is due. Every seventh item has a badge. A label above the grid
//! says the selection and the last item activated (a double-click or
//! Return).
class ThumbnailGridDemo: public controls::Base
{
public:
    GWENI_CONTROL(ThumbnailGridDemo, controls::Base);

public:
    static constexpr size_t ItemCount=10000;
    static constexpr int ThumbnailWidth=64;
    static constexpr int ThumbnailHeight=48;

    controls::ThumbnailGrid *grid() const { return m_grid; }
    controls::Label *status() const { return m_status; }

    //! Seconds from item index's request to its bytes.
    static double deliveryDelay(size_t index);
    //! Item index's image: an RGB PNG (stored, not compressed) of
    //! ThumbnailWidth x ThumbnailHeight, a gradient in a hue of its own with
    //! a disc placed by the index.
    static std::vector<uint8_t> makeThumbnail(size_t index);

    //! Requests waiting for their bytes (alive or not).
    size_t pendingCount() const { return m_pending.size(); }
    //! Paused, nothing is delivered until deliverAll() or the pause ends (a
    //! scenario delivering on its own schedule).
    void setDeliveryPaused(bool paused);
    //! Fills every waiting handle still held, now.
    void deliverAll();
    //! Whether the label follows the selection and activation (on by
    //! default): off, a scenario's key frames are the grid's alone. Turned on
    //! it says what it holds now.
    void setStatusFollowing(bool following);
    //! Whether a delivery timer is pending.
    bool isDelivering() const { return m_timer.valid(); }

private:
    struct Request
    {
        std::weak_ptr<ImageHandle> handle;
        size_t index;
        double due;
    };

    std::shared_ptr<ImageHandle> resolve(size_t index);
    //! The timer's call: the requests due by now filled, the timer set again
    //! for the next one.
    void deliverDue();
    //! The timer at the earliest due request, if it is not already.
    void scheduleDelivery();
    void updateStatus();
    void onSelectionChange(event::Info info);
    void onActivated(event::Info info);

    controls::ThumbnailGrid *m_grid=nullptr;
    controls::Label *m_status=nullptr;
    std::deque<Request> m_pending;
    bool m_paused=false;
    bool m_statusFollowing=true;
    controls::TimerHandle m_timer;
    double m_timerDue=0.0;
    String m_activated;
};

}//namespace gweni

#endif//_gweni_thumbnailGrid_example_h_
