/*
 *  Gweni demo
 *  See license in gweni.h
 */
#include "demo/thumbnailGrid.h"
#include "gweni/platforms/platform.h"
#include "gweni/controls/label.h"
#include "gweni/controls/thumbnailGrid.h"
#include "gweni/imageHandle.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace gweni
{

namespace
{

uint32_t crc32(const uint8_t *data, size_t size, uint32_t crc=0)
{
    static uint32_t table[256];
    static bool made=false;

    if(!made)
    {
        for(uint32_t n=0; n < 256; ++n)
        {
            uint32_t c=n;

            for(int k=0; k < 8; ++k)
                c=(c&1)?0xedb88320u^(c >> 1):c >> 1;
            table[n]=c;
        }
        made=true;
    }

    crc=~crc;
    for(size_t i=0; i < size; ++i)
        crc=table[(crc^data[i])&0xff]^(crc >> 8);
    return ~crc;
}

void putBigEndian(std::vector<uint8_t> &bytes, uint32_t value)
{
    for(int shift=24; shift >= 0; shift-=8)
        bytes.push_back(static_cast<uint8_t>(value >> shift));
}

void putChunk(std::vector<uint8_t> &png, const char type[4], const std::vector<uint8_t> &data)
{
    std::vector<uint8_t> body(type, type+4);

    body.insert(body.end(), data.begin(), data.end());
    putBigEndian(png, static_cast<uint32_t>(data.size()));
    png.insert(png.end(), body.begin(), body.end());
    putBigEndian(png, crc32(body.data(), body.size()));
}

//! RGB8 rows as a PNG, the zlib stream stored (no compression): what a
//! decoder needs, in a few lines, for the demo's generated images.
std::vector<uint8_t> encodePng(int width, int height, const std::vector<uint8_t> &rgb)
{
    std::vector<uint8_t> raw;

    raw.reserve(static_cast<size_t>(height)*(1+3*width));
    for(int y=0; y < height; ++y)
    {
        raw.push_back(0);   // filter: none
        raw.insert(raw.end(), rgb.begin()+static_cast<size_t>(y)*3*width,
            rgb.begin()+static_cast<size_t>(y+1)*3*width);
    }

    std::vector<uint8_t> zlib={0x78, 0x01};
    uint32_t a=1, b=0;

    for(uint8_t byte : raw)
    {
        a=(a+byte)%65521;
        b=(b+a)%65521;
    }
    for(size_t at=0; at < raw.size() || at == 0;)
    {
        const size_t length=std::min<size_t>(65535, raw.size()-at);
        const bool last=(at+length == raw.size());

        zlib.push_back(last?1:0);
        zlib.push_back(static_cast<uint8_t>(length));
        zlib.push_back(static_cast<uint8_t>(length >> 8));
        zlib.push_back(static_cast<uint8_t>(~length));
        zlib.push_back(static_cast<uint8_t>(~length >> 8));
        zlib.insert(zlib.end(), raw.begin()+at, raw.begin()+at+length);
        at+=length;
        if(last)
            break;
    }
    putBigEndian(zlib, (b << 16)|a);

    std::vector<uint8_t> png={0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    std::vector<uint8_t> header;

    putBigEndian(header, static_cast<uint32_t>(width));
    putBigEndian(header, static_cast<uint32_t>(height));
    header.insert(header.end(), {8, 2, 0, 0, 0});
    putChunk(png, "IHDR", header);
    putChunk(png, "IDAT", zlib);
    putChunk(png, "IEND", {});
    return png;
}

//! A hue in 0..360 at full saturation and the given value, as 8-bit RGB.
void hueColor(float hue, float value, uint8_t out[3])
{
    const float h=std::fmod(hue, 360.0f)/60.0f;
    const float x=1.0f-std::fabs(std::fmod(h, 2.0f)-1.0f);
    float r=0, g=0, b=0;

    switch(static_cast<int>(h))
    {
    case 0: r=1; g=x; break;
    case 1: r=x; g=1; break;
    case 2: g=1; b=x; break;
    case 3: g=x; b=1; break;
    case 4: r=x; b=1; break;
    default: r=1; b=x; break;
    }
    out[0]=static_cast<uint8_t>(std::lround(r*value*255.0f));
    out[1]=static_cast<uint8_t>(std::lround(g*value*255.0f));
    out[2]=static_cast<uint8_t>(std::lround(b*value*255.0f));
}

}//namespace

GWENI_CONTROL_CONSTRUCTOR(ThumbnailGridDemo)
{
    setDock(DockPosition::Center);

    m_status=newChild<controls::Label>();
    m_status->setDock(DockPosition::Top);
    m_status->setMargin(Margin(10, 8, 10, 4));

    m_grid=newChild<controls::ThumbnailGrid>();
    m_grid->setDock(DockPosition::Center);
    m_grid->setMargin(Margin(10, 4, 10, 10));
    m_grid->setCellSize(112, 104);
    m_grid->setGap(8);
    m_grid->setSelectionMode(controls::SelectionMode::Multiple);
    m_grid->setCellBinder([](controls::Base *cell, size_t index)
        {
            auto *thumbnail=static_cast<controls::ThumbnailCell *>(cell);

            thumbnail->setText("Asset "+std::to_string(index+1));
            thumbnail->setBadgeCount(index%7 == 0?static_cast<int>(index%9)+1:0);
        });
    m_grid->setImageResolver([this](size_t index) { return resolve(index); });
    m_grid->setItemCount(ItemCount);
    m_grid->onSelectionChange.add(this, &ThumbnailGridDemo::onSelectionChange);
    m_grid->onItemActivated.add(this, &ThumbnailGridDemo::onActivated);
    updateStatus();
}

double ThumbnailGridDemo::deliveryDelay(size_t index)
{
    return (6+static_cast<int>((index*7)%24))/60.0;
}

std::vector<uint8_t> ThumbnailGridDemo::makeThumbnail(size_t index)
{
    const int width=ThumbnailWidth;
    const int height=ThumbnailHeight;
    const float hue=static_cast<float>((index*37)%360);
    // the disc's centre and radius, from the index
    const float cx=8.0f+static_cast<float>((index*13)%(width-16));
    const float cy=8.0f+static_cast<float>((index*5)%(height-16));
    const float radius=6.0f+static_cast<float>(index%5)*2.0f;
    uint8_t top[3], bottom[3], disc[3];
    std::vector<uint8_t> rgb(static_cast<size_t>(width)*height*3);

    hueColor(hue, 0.85f, top);
    hueColor(hue+40.0f, 0.35f, bottom);
    hueColor(hue+180.0f, 0.95f, disc);
    for(int y=0; y < height; ++y)
    {
        const float t=static_cast<float>(y)/(height-1);

        for(int x=0; x < width; ++x)
        {
            uint8_t *pixel=&rgb[(static_cast<size_t>(y)*width+x)*3];
            const float dx=x+0.5f-cx;
            const float dy=y+0.5f-cy;
            const bool inside=dx*dx+dy*dy <= radius*radius;

            for(int c=0; c < 3; ++c)
                pixel[c]=inside?disc[c]:static_cast<uint8_t>(std::lround(top[c]+(bottom[c]-top[c])*t));
        }
    }
    return encodePng(width, height, rgb);
}

// A handle made now and filled later, deliveryDelay seconds on. A handle
// the grid let go of before then is never filled.
std::shared_ptr<ImageHandle> ThumbnailGridDemo::resolve(size_t index)
{
    std::shared_ptr<ImageHandle> handle=ImageHandle::create();

    m_pending.push_back({handle, index, platform::getTimeInSeconds()+deliveryDelay(index)});
    scheduleDelivery();
    return handle;
}

void ThumbnailGridDemo::scheduleDelivery()
{
    controls::Canvas *canvas=getCanvas();

    if(m_paused || m_pending.empty() || !canvas)
        return;

    double due=m_pending.front().due;

    for(const Request &request : m_pending)
        due=std::min(due, request.due);
    if(m_timer && canvas->timerPending(m_timer) && m_timerDue <= due)
        return;
    if(m_timer)
        canvas->cancel(m_timer);
    m_timerDue=due;
    m_timer=canvas->after(std::max(0.0, due-platform::getTimeInSeconds()), [this]() { deliverDue(); }, this);
}

void ThumbnailGridDemo::deliverDue()
{
    const double now=platform::getTimeInSeconds();

    m_timer=controls::TimerHandle();
    for(auto it=m_pending.begin(); it != m_pending.end();)
    {
        if(it->due > now)
        {
            ++it;
            continue;
        }
        if(std::shared_ptr<ImageHandle> handle=it->handle.lock())
            handle->setBytes(makeThumbnail(it->index));
        it=m_pending.erase(it);
    }
    scheduleDelivery();
}

void ThumbnailGridDemo::setDeliveryPaused(bool paused)
{
    m_paused=paused;
    if(paused && m_timer)
    {
        if(controls::Canvas *canvas=getCanvas())
            canvas->cancel(m_timer);
        m_timer=controls::TimerHandle();
    }
    scheduleDelivery();
}

void ThumbnailGridDemo::deliverAll()
{
    for(const Request &request : m_pending)
    {
        if(std::shared_ptr<ImageHandle> handle=request.handle.lock())
            handle->setBytes(makeThumbnail(request.index));
    }
    m_pending.clear();
}

void ThumbnailGridDemo::setStatusFollowing(bool following)
{
    m_statusFollowing=following;
    if(following)
        updateStatus();
}

void ThumbnailGridDemo::updateStatus()
{
    if(!m_statusFollowing)
        return;

    const size_t selected=m_grid->getSelectedKeys().size();
    String text=std::to_string(ItemCount)+" generated assets, each delivered some frames after it is asked for. ";

    if(selected == 0)
        text+="Click, Ctrl+click or Shift+click to select.";
    else if(selected == 1)
    {
        // the one key in the set (the focus and the anchor may be elsewhere)
        const size_t item=m_grid->itemForKey(*m_grid->getSelectedKeys().begin());

        text+="Selected: Asset "+std::to_string(item+1)+".";
    }
    else
        text+="Selected: "+std::to_string(selected)+" assets.";
    if(!m_activated.empty())
        text+=" Opened: "+m_activated+".";
    m_status->setText(text);
}

void ThumbnailGridDemo::onSelectionChange(event::Info)
{
    updateStatus();
}

void ThumbnailGridDemo::onActivated(event::Info info)
{
    m_activated="Asset "+std::to_string(info.integer+1);
    updateStatus();
}

}//namespace gweni
