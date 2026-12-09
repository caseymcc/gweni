#include "gweni/skins/textured/texturedSkin.h"
#include "gweni/skins/textured/tokyoNight.h"
#include "gweni/text/tokenizer.h"

#include "gweni/utils/json.h"
#include "gweni/utils/filesystem.h"

#include <rapidjson/reader.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <imglib/imageIo.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <iterator>
#include <map>
#include <set>
#include <vector>

namespace gweni
{
namespace skin
{
namespace textured
{

bool TexturedSkin::init(std::string fileName)
{
    // the config's fonts and glyph fallback chains go first: loadConfig loads the
    // default font (skin::Base's, OpenSans 11, or what setDefaultFont set before
    // this) once they are set, so it is not loaded again for them; and here if
    // the config could not be read
    // an app's theme entries added from now on are late (themeEntries.h)
    internal::markSkinInitialized();
    const bool loaded=loadConfig(fileName);

    loadDefaultFont();

//    m_texture.name=TextureName;
//    m_texture.readable=true;
//    gweni::renderer::Base *render=getRenderer();
//    render->getLoader().loadTexture(m_texture); // Readable texture
//    const TextureData &texData=render->getTextureData(m_texture);


//    Colors.Window.TitleActive=render->pixelColor(m_texture, 4 + 8 * 0, 508, Color(255, 0, 0));
//    Colors.Window.TitleInactive=render->pixelColor(m_texture, 4 + 8 * 1, 508, Color(255, 255, 0));
//    Colors.Button.Normal=render->pixelColor(m_texture, 4 + 8 * 2, 508, Color(255, 255, 0));
//    Colors.Button.Hover=render->pixelColor(m_texture, 4 + 8 * 3, 508, Color(255, 255, 0));
//    Colors.Button.Down=render->pixelColor(m_texture, 4 + 8 * 2, 500, Color(255, 255, 0));
//    Colors.Button.Disabled=render->pixelColor(m_texture, 4 + 8 * 3, 500, Color(255, 255, 0));
//    Colors.Tab.Active.Normal=render->pixelColor(m_texture, 4 + 8 * 4, 508, Color(255, 255, 0));
//    Colors.Tab.Active.Hover=render->pixelColor(m_texture, 4 + 8 * 5, 508, Color(255, 255, 0));
//    Colors.Tab.Active.Down=render->pixelColor(m_texture, 4 + 8 * 4, 500, Color(255, 255, 0));
//    Colors.Tab.Active.Disabled=render->pixelColor(m_texture, 4 + 8 * 5, 500, Color(255, 255, 0));
//    Colors.Tab.Inactive.Normal=render->pixelColor(m_texture, 4 + 8 * 6, 508, Color(255, 255, 0));
//    Colors.Tab.Inactive.Hover=render->pixelColor(m_texture, 4 + 8 * 7, 508, Color(255, 255, 0));
//    Colors.Tab.Inactive.Down=render->pixelColor(m_texture, 4 + 8 * 6, 500, Color(255, 255, 0));
//    Colors.Tab.Inactive.Disabled=render->pixelColor(m_texture, 4 + 8 * 7, 500, Color(255, 255, 0));
//    Colors.Label.Default=render->pixelColor(m_texture, 4 + 8 * 8, 508, Color(255, 255, 0));
//    Colors.Label.Bright=render->pixelColor(m_texture, 4 + 8 * 9, 508, Color(255, 255, 0));
//    Colors.Label.Dark=render->pixelColor(m_texture, 4 + 8 * 8, 500, Color(255, 255, 0));
//    Colors.Label.Highlight=render->pixelColor(m_texture, 4 + 8 * 9, 500, Color(255, 255, 0));
//    Colors.Tree.Lines=render->pixelColor(m_texture, 4 + 8 * 10, 508, Color(255, 255, 0));
//    Colors.Tree.Normal=render->pixelColor(m_texture, 4 + 8 * 11, 508, Color(255, 255, 0));
//    Colors.Tree.Hover=render->pixelColor(m_texture, 4 + 8 * 10, 500, Color(255, 255, 0));
//    Colors.Tree.Selected=render->pixelColor(m_texture, 4 + 8 * 11, 500, Color(255, 255, 0));
//    Colors.Properties.Line_Normal=render->pixelColor(m_texture, 4 + 8 * 12, 508, Color(255, 255, 0));
//    Colors.Properties.Line_Selected=render->pixelColor(m_texture, 4 + 8 * 13, 508, Color(255, 255, 0));
//    Colors.Properties.Line_Hover=render->pixelColor(m_texture, 4 + 8 * 12, 500, Color(255, 255, 0));
//    Colors.Properties.Title=render->pixelColor(m_texture, 4 + 8 * 13, 500, Color(255, 255, 0));
//    Colors.Properties.Column_Normal=render->pixelColor(m_texture, 4 + 8 * 14, 508, Color(255, 255, 0));
//    Colors.Properties.Column_Selected=render->pixelColor(m_texture, 4 + 8 * 15, 508, Color(255, 255, 0));
//    Colors.Properties.Column_Hover=render->pixelColor(m_texture, 4 + 8 * 14, 500, Color(255, 255, 0));
//    Colors.Properties.Border=render->pixelColor(m_texture, 4 + 8 * 15, 500, Color(255, 255, 0));
//    Colors.Properties.Label_Normal=render->pixelColor(m_texture, 4 + 8 * 16, 508, Color(255, 255, 0));
//    Colors.Properties.Label_Selected=render->pixelColor(m_texture, 4 + 8 * 17, 508, Color(255, 255, 0));
//    Colors.Properties.Label_Hover=render->pixelColor(m_texture, 4 + 8 * 16, 500, Color(255, 255, 0));
//    Colors.TooltipText=render->pixelColor(m_texture, 4 + 8 * 19, 508, Color(255, 255, 0));
//    Colors.Category.Header=render->pixelColor(m_texture, 4 + 8 * 18, 500, Color(255, 255, 0));
//    Colors.Category.Header_Closed=render->pixelColor(m_texture, 4 + 8 * 19, 500, Color(255, 255, 0));
//    Colors.Category.Line.Text=render->pixelColor(m_texture, 4 + 8 * 20, 508, Color(255, 255, 0));
//    Colors.Category.Line.Text_Hover=render->pixelColor(m_texture, 4 + 8 * 21, 508, Color(255, 255, 0));
//    Colors.Category.Line.Text_Selected=render->pixelColor(m_texture, 4 + 8 * 20, 500, Color(255, 255, 0));
//    Colors.Category.Line.Button=render->pixelColor(m_texture, 4 + 8 * 21, 500, Color(255, 255, 0));
//    Colors.Category.Line.Button_Hover=render->pixelColor(m_texture, 4 + 8 * 22, 508, Color(255, 255, 0));
//    Colors.Category.Line.Button_Selected=render->pixelColor(m_texture, 4 + 8 * 23, 508, Color(255, 255, 0));
//    Colors.Category.LineAlt.Text=render->pixelColor(m_texture, 4 + 8 * 22, 500, Color(255, 255, 0));
//    Colors.Category.LineAlt.Text_Hover=render->pixelColor(m_texture, 4 + 8 * 23, 500, Color(255, 255, 0));
//    Colors.Category.LineAlt.Text_Selected=render->pixelColor(m_texture, 4 + 8 * 24, 508, Color(255, 255, 0));
//    Colors.Category.LineAlt.Button=render->pixelColor(m_texture, 4 + 8 * 25, 508, Color(255, 255, 0));
//    Colors.Category.LineAlt.Button_Hover=render->pixelColor(m_texture, 4 + 8 * 24, 500, Color(255, 255, 0));
//    Colors.Category.LineAlt.Button_Selected=render->pixelColor(m_texture, 4 + 8 * 25, 500, Color(255, 255, 0));
//    Textures.Shadow.init(&m_texture, texData, 448, 0, 31, 31, Margin(8, 8, 8, 8));
//    Textures.Tooltip.init(&m_texture, texData, 128, 320, 127, 31, Margin(8, 8, 8, 8));
//    Textures.StatusBar.init(&m_texture, texData, 128, 288, 127, 31, Margin(8, 8, 8, 8));
//    Textures.Selection.init(&m_texture, texData, 384, 32, 31, 31, Margin(4, 4, 4, 4));
//    Textures.Panel.Normal.init(&m_texture, texData, 256, 0, 63, 63, Margin(16, 16, 16, 16));
//    Textures.Panel.Bright.init(&m_texture, texData, 256 + 64, 0, 63, 63, Margin(16, 16, 16, 16));
//    Textures.Panel.Dark.init(&m_texture, texData, 256, 64, 63, 63, Margin(16, 16, 16, 16));
//    Textures.Panel.Highlight.init(&m_texture, texData, 256 + 64, 64, 63, 63, Margin(16, 16, 16, 16));
//    Textures.Window.Normal.init(&m_texture, texData, 0, 0, 127, 127, Margin(8, 32, 8, 8));
//    Textures.Window.Inactive.init(&m_texture, texData, 128, 0, 127, 127, Margin(8, 32, 8, 8));
//    Textures.CheckBox.Active.Checked.init(&m_texture, texData, 448, 32, 15, 15);
//    Textures.CheckBox.Active.Normal.init(&m_texture, texData, 464, 32, 15, 15);
//    Textures.CheckBox.Disabled.Checked.init(&m_texture, texData, 448, 48, 15, 15);
//    Textures.CheckBox.Disabled.Normal.init(&m_texture, texData, 464, 48, 15, 15);
//    Textures.RadioButton.Active.Checked.init(&m_texture, texData, 448, 64, 15, 15);
//    Textures.RadioButton.Active.Normal.init(&m_texture, texData, 464, 64, 15, 15);
//    Textures.RadioButton.Disabled.Checked.init(&m_texture, texData, 448, 80, 15, 15);
//    Textures.RadioButton.Disabled.Normal.init(&m_texture, texData, 464, 80, 15, 15);
//    Textures.TextBox.Normal.init(&m_texture, texData, 0, 150, 127, 21, Margin(4, 4, 4, 4));
//    Textures.TextBox.Focus.init(&m_texture, texData, 0, 172, 127, 21, Margin(4, 4, 4, 4));
//    Textures.TextBox.Disabled.init(&m_texture, texData, 0, 193, 127, 21, Margin(4, 4, 4, 4));
//    Textures.Menu.Strip.init(&m_texture, texData, 0, 128, 127, 21, Margin(1, 1, 1, 1));
//    Textures.Menu.BackgroundWithMargin.init(&m_texture, texData, 128, 128, 127, 63, Margin(24, 8, 8, 8));
//    Textures.Menu.Background.init(&m_texture, texData, 128, 192, 127, 63, Margin(8, 8, 8, 8));
//    Textures.Menu.Hover.init(&m_texture, texData, 128, 256, 127, 31, Margin(8, 8, 8, 8));
//    Textures.Menu.RightArrow.init(&m_texture, texData, 464, 112, 15, 15);
//    Textures.Menu.Check.init(&m_texture, texData, 448, 112, 15, 15);
//    Textures.Tab.Control.init(&m_texture, texData, 0, 256, 127, 127, Margin(8, 8, 8, 8));
//    Textures.Tab.Bottom.Active.init(&m_texture, texData, 0, 416, 63, 31, Margin(8, 8, 8, 8));
//    Textures.Tab.Bottom.Inactive.init(&m_texture, texData, 0 + 128, 416, 63, 31, Margin(8, 8, 8, 8));
//    Textures.Tab.Top.Active.init(&m_texture, texData, 0, 384, 63, 31, Margin(8, 8, 8, 8));
//    Textures.Tab.Top.Inactive.init(&m_texture, texData, 0 + 128, 384, 63, 31, Margin(8, 8, 8, 8));
//    Textures.Tab.Left.Active.init(&m_texture, texData, 64, 384, 31, 63, Margin(8, 8, 8, 8));
//    Textures.Tab.Left.Inactive.init(&m_texture, texData, 64 + 128, 384, 31, 63, Margin(8, 8, 8, 8));
//    Textures.Tab.Right.Active.init(&m_texture, texData, 96, 384, 31, 63, Margin(8, 8, 8, 8));
//    Textures.Tab.Right.Inactive.init(&m_texture, texData, 96 + 128, 384, 31, 63, Margin(8, 8, 8, 8));
//    Textures.Tab.HeaderBar.init(&m_texture, texData, 128, 352, 127, 31, Margin(4, 4, 4, 4));
//    Textures.Tree.Background.init(&m_texture, texData, 256, 128, 127, 127, Margin(16, 16, 16, 16));
//    Textures.Tree.Plus.init(&m_texture, texData, 448, 96, 15, 15);
//    Textures.Tree.Minus.init(&m_texture, texData, 464, 96, 15, 15);
//    Textures.Input.Button.Normal.init(&m_texture, texData, 480, 0, 31, 31, Margin(8, 8, 8, 8));
//    Textures.Input.Button.Hovered.init(&m_texture, texData, 480, 32, 31, 31, Margin(8, 8, 8, 8));
//    Textures.Input.Button.Disabled.init(&m_texture, texData, 480, 64, 31, 31, Margin(8, 8, 8, 8));
//    Textures.Input.Button.Pressed.init(&m_texture, texData, 480, 96, 31, 31, Margin(8, 8, 8, 8));
//
//    for(int i=0; i < 4; i++)
//    {
//        Textures.Scroller.Button.Normal[i].init(&m_texture, texData, 464 + 0, 208 + i * 16, 15, 15, Margin(2, 2, 2, 2));
//        Textures.Scroller.Button.Hover[i].init(&m_texture, texData, 480, 208 + i * 16, 15, 15, Margin(2, 2, 2, 2));
//        Textures.Scroller.Button.Down[i].init(&m_texture, texData, 464, 272 + i * 16, 15, 15, Margin(2, 2, 2, 2));
//        Textures.Scroller.Button.Disabled[i].init(&m_texture, texData, 480 + 48, 272 + i * 16, 15, 15, Margin(2, 2, 2, 2));
//    }
//
//    Textures.Scroller.TrackV.init(&m_texture, texData, 384, 208, 15, 127, Margin(4, 4, 4, 4));
//    Textures.Scroller.ButtonV_Normal.init(&m_texture, texData, 384 + 16, 208, 15, 127, Margin(4, 4, 4, 4));
//    Textures.Scroller.ButtonV_Hover.init(&m_texture, texData, 384 + 32, 208, 15, 127, Margin(4, 4, 4, 4));
//    Textures.Scroller.ButtonV_Down.init(&m_texture, texData, 384 + 48, 208, 15, 127, Margin(4, 4, 4, 4));
//    Textures.Scroller.ButtonV_Disabled.init(&m_texture, texData, 384 + 64, 208, 15, 127, Margin(4, 4, 4, 4));
//    Textures.Scroller.TrackH.init(&m_texture, texData, 384, 128, 127, 15, Margin(4, 4, 4, 4));
//    Textures.Scroller.ButtonH_Normal.init(&m_texture, texData, 384, 128 + 16, 127, 15, Margin(4, 4, 4, 4));
//    Textures.Scroller.ButtonH_Hover.init(&m_texture, texData, 384, 128 + 32, 127, 15, Margin(4, 4, 4, 4));
//    Textures.Scroller.ButtonH_Down.init(&m_texture, texData, 384, 128 + 48, 127, 15, Margin(4, 4, 4, 4));
//    Textures.Scroller.ButtonH_Disabled.init(&m_texture, texData, 384, 128 + 64, 127, 15, Margin(4, 4, 4, 4));
//    Textures.Input.ListBox.Background.init(&m_texture, texData, 256, 256, 63, 127, Margin(8, 8, 8, 8));
//    Textures.Input.ListBox.Hovered.init(&m_texture, texData, 320, 320, 31, 31, Margin(8, 8, 8, 8));
//    Textures.Input.ListBox.EvenLine.init(&m_texture, texData, 352, 256, 31, 31, Margin(8, 8, 8, 8));
//    Textures.Input.ListBox.OddLine.init(&m_texture, texData, 352, 288, 31, 31, Margin(8, 8, 8, 8));
//    Textures.Input.ListBox.EvenLineSelected.init(&m_texture, texData, 320, 256, 31, 31, Margin(8, 8, 8, 8));
//    Textures.Input.ListBox.OddLineSelected.init(&m_texture, texData, 320, 288, 31, 31, Margin(8, 8, 8, 8));
//    Textures.Input.ComboBox.Normal.init(&m_texture, texData, 384, 336, 127, 31, Margin(8, 8, 32, 8));
//    Textures.Input.ComboBox.Hover.init(&m_texture, texData, 384, 336 + 32, 127, 31, Margin(8, 8, 32, 8));
//    Textures.Input.ComboBox.Down.init(&m_texture, texData, 384, 336 + 64, 127, 31, Margin(8, 8, 32, 8));
//    Textures.Input.ComboBox.Disabled.init(&m_texture, texData, 384, 336 + 96, 127, 31, Margin(8, 8, 32, 8));
//    Textures.Input.ComboBox.Button.Normal.init(&m_texture, texData, 496, 272, 15, 15);
//    Textures.Input.ComboBox.Button.Hover.init(&m_texture, texData, 496, 272 + 16, 15, 15);
//    Textures.Input.ComboBox.Button.Down.init(&m_texture, texData, 496, 272 + 32, 15, 15);
//    Textures.Input.ComboBox.Button.Disabled.init(&m_texture, texData, 496, 272 + 48, 15, 15);
//    Textures.Input.UpDown.Up.Normal.init(&m_texture, texData, 384, 112, 7, 7);
//    Textures.Input.UpDown.Up.Hover.init(&m_texture, texData, 384 + 8, 112, 7, 7);
//    Textures.Input.UpDown.Up.Down.init(&m_texture, texData, 384 + 16, 112, 7, 7);
//    Textures.Input.UpDown.Up.Disabled.init(&m_texture, texData, 384 + 24, 112, 7, 7);
//    Textures.Input.UpDown.Down.Normal.init(&m_texture, texData, 384, 120, 7, 7);
//    Textures.Input.UpDown.Down.Hover.init(&m_texture, texData, 384 + 8, 120, 7, 7);
//    Textures.Input.UpDown.Down.Down.init(&m_texture, texData, 384 + 16, 120, 7, 7);
//    Textures.Input.UpDown.Down.Disabled.init(&m_texture, texData, 384 + 24, 120, 7, 7);
//    Textures.ProgressBar.Back.init(&m_texture, texData, 384, 0, 31, 31, Margin(8, 8, 8, 8));
//    Textures.ProgressBar.Front.init(&m_texture, texData, 384 + 32, 0, 31, 31, Margin(8, 8, 8, 8));
//    Textures.Input.Slider.H.Normal.init(&m_texture, texData, 416, 32, 15, 15);
//    Textures.Input.Slider.H.Hover.init(&m_texture, texData, 416, 32 + 16, 15, 15);
//    Textures.Input.Slider.H.Down.init(&m_texture, texData, 416, 32 + 32, 15, 15);
//    Textures.Input.Slider.H.Disabled.init(&m_texture, texData, 416, 32 + 48, 15, 15);
//    Textures.Input.Slider.V.Normal.init(&m_texture, texData, 416 + 16, 32, 15, 15);
//    Textures.Input.Slider.V.Hover.init(&m_texture, texData, 416 + 16, 32 + 16, 15, 15);
//    Textures.Input.Slider.V.Down.init(&m_texture, texData, 416 + 16, 32 + 32, 15, 15);
//    Textures.Input.Slider.V.Disabled.init(&m_texture, texData, 416 + 16, 32 + 48, 15, 15);
//    Textures.CategoryList.Outer.init(&m_texture, texData, 256, 384, 63, 63, Margin(8, 8, 8, 8));
//    Textures.CategoryList.Inner.init(&m_texture, texData, 256 + 64, 384, 63, 63, Margin(8, 21, 8, 8));
//    Textures.CategoryList.Header.init(&m_texture, texData, 320, 352, 63, 31, Margin(8, 8, 8, 8));
//    Textures.GroupBox.init(&m_texture, texData, 0, 448, 31, 31, Margin(8, 8, 8, 8));
    return loaded;
}

std::unique_ptr<Control> TexturedSkin::getControlRenderer(std::string typeName)
{
    return ControlFactory::create(this, typeName);
}

void TexturedSkin::drawControl(controls::Base *controls)
{

}

size_t TexturedSkin::getColorId(std::string name)
{
    IndexMap::iterator iter=m_colorIndex.find(name);

    if(iter == m_colorIndex.end())
        return std::numeric_limits<size_t>::max();

    return iter->second;
}

void TexturedSkin::loadColors(const json::Value &jsonColors)
{
    if(!jsonColors.IsArray())
        return;


    for(const json::Value &jsonColor:jsonColors.GetArray())
    {
        std::string name=rapidjson::getValue<std::string>(jsonColor, "name");
        std::vector<uint8_t> colors=rapidjson::getVector<uint8_t>(jsonColor, "color");

        if(colors.size() < 3)
            continue;

        m_colors.emplace_back(colors[0], colors[1], colors[2], 255);
        m_colorIndex[name]=m_colors.size();
    }
}

size_t TexturedSkin::getTextureEntryId(std::string_view name)
{
    IndexMap::iterator iter=m_textureEntryIndex.find(name.data());

    if(iter == m_textureEntryIndex.end())
        return std::numeric_limits<size_t>::max();

    return iter->second;
}

void TexturedSkin::loadTextureMap(const json::Value &jsonMap)
{
    if(!jsonMap.IsArray())
        return;

    for(const json::Value &jsonEntry:jsonMap.GetArray())
    {
        std::string name=rapidjson::getValue<std::string>(jsonEntry, "name");
        std::vector<uint64_t> boundingBox=rapidjson::getVector<uint64_t>(jsonEntry, "bbox");
        std::vector<uint64_t> margin;

        if(jsonEntry.HasMember("margin"))
            margin=rapidjson::getVector<uint64_t>(jsonEntry, "margin");

        if(margin.empty())
        {
            m_textureEntries.emplace_back(name, glm::ivec4{boundingBox[0], boundingBox[1], boundingBox[2], boundingBox[3]});
        }
        else
        {
            m_textureEntries.emplace_back(name,
                glm::ivec4{boundingBox[0], boundingBox[1], boundingBox[2], boundingBox[3]},
                glm::ivec4{margin[0], margin[1], margin[2], margin[3]}
            );
        }
        m_textureEntryIndex.emplace(name, m_textureEntries.size()-1);
    }
}

namespace
{
bool readWholeFile(const std::string &path, std::string &text, bool &exists, std::string &error);
}

bool TexturedSkin::loadConfig(std::string configFileName)
{
    // The name is resolved through the application's ResourcePaths, like
    // fonts and textures, so callers pass a bare name ("DefaultSkin.json").
    const std::string configPath=getRenderer()->getResourcePaths().getPath(ResourcePaths::Type::Other, configFileName);

    // A config that cannot be used leaves the compiled text colours, so labels
    // stay readable, and every surface magenta, so the missing theme shows.
    auto unusable=[this]()
    {
        setThemeColors();
        tokyonight::setAllSurfacesMissing();
        return false;
    };

    // fopen succeeds on a directory on Linux, and the reads after it fail.
    // (A path whose status cannot be read is left to fopen to report.)
    bool isDirectory=false;

    try { isDirectory=fs::is_directory(configPath); } catch(...) {}

    if(isDirectory)
    {
        std::cerr<<"Unable to open skin config "<<configPath<<": "<<strerror(EISDIR)<<"\n";
        return unusable();
    }

    std::string text;
    bool exists=false;
    std::string error;

    // Binary and to the end: a text-mode read sized by ftell comes up short
    // on a CRLF file where the CRT turns CRLF into LF, and a file with no
    // size (a FIFO) has no ftell to size it by.
    if(!readWholeFile(configPath, text, exists, error))
    {
        if(exists)
            std::cerr<<"Unable to read skin config "<<configPath<<"\n";
        else
            std::cerr<<"Unable to open skin config "<<configPath<<": "<<error<<"\n";
        return unusable();
    }

    json::Document jsonDoc;
    
    jsonDoc.Parse(text.c_str(), text.size());

    if(jsonDoc.HasParseError())
    {
        json::OffsetInfo offsetInfo=json::getOffsetInfo(text, jsonDoc.GetErrorOffset());

        std::cerr<<"Skin parse error in "<<configPath<<" (offset "<<offsetInfo.line<<", "<<offsetInfo.pos<<"): "<<json::GetParseError_En(jsonDoc.GetParseError())<<"\n";
        return unusable();
    }

    if(!jsonDoc.IsObject())
    {
        std::cerr<<"Skin config "<<configPath<<" is not a JSON object\n";
        return unusable();
    }

    // a missing font file is reported and init fails, the default face standing
    // in for it
    const bool fontsFound=loadFonts(jsonDoc);

    // a missing atlas is reported and init fails, but the rest of the config
    // still applies: no converted control draws from it
    bool textureLoaded=true;

    if(jsonDoc.HasMember("colors"))
        loadColors(jsonDoc["colors"]);

    if(jsonDoc.HasMember("textureFileName"))
    {
        std::string fileName=rapidjson::getValue<std::string>(jsonDoc, "textureFileName");

        m_texture.name=fileName;
        m_texture.readable=true;
        
        if(getRenderer()->getLoader().loadTexture(m_texture) != Texture::Status::Loaded)
        {
            std::cerr<<"Unable to load skin texture "
                <<getRenderer()->getResourcePaths().getPath(ResourcePaths::Type::Texture, fileName)<<"\n";
            textureLoaded=false;
        }
    }
        
    if(jsonDoc.HasMember("map"))
        loadTextureMap(jsonDoc["map"]);

    setThemeColors();

    // Optional "theme" object in the skin JSON overrides the compiled Tokyo Night
    // surfaces / text colors, so the theme is swappable without recompiling.
    if(jsonDoc.HasMember("theme"))
    {
        if(jsonDoc["theme"].IsObject())
            loadTheme(jsonDoc["theme"]);
        else
            std::cerr<<"theme \"theme\" must be an object\n";
    }

    return textureLoaded && fontsFound;
}

bool TexturedSkin::loadFonts(const json::Value &jsonDoc)
{
    ResourcePaths &paths=getRenderer()->getResourcePaths();
    std::set<std::string> reported;
    std::map<std::string, FontFamily> families;
    bool found=true;

    // "fonts": family name -> its faces, each style a face name; the renderer
    // finds each style's file when a font of it is first loaded and draws a
    // style without one in the regular face
    if(jsonDoc.HasMember("fonts"))
    {
        const json::Value &table=jsonDoc["fonts"];

        if(!table.IsObject())
            std::cerr<<"skin \"fonts\" must be an object\n";
        else
        {
            for(const auto &member:table.GetObject())
            {
                const std::string name=member.name.GetString();
                FontFamily family;
                bool valid=member.value.IsObject();

                if(name.empty() || name[0] == '_')
                    continue;
                if(valid)
                {
                    for(const auto &style:member.value.GetObject())
                    {
                        const std::string key=style.name.GetString();
                        String *face=(key == "regular")?&family.regular:(key == "bold")?&family.bold:
                            (key == "italic")?&family.italic:(key == "boldItalic")?&family.boldItalic:nullptr;

                        if((face == nullptr) || !style.value.IsString())
                            valid=false;
                        else
                            *face=style.value.GetString();
                    }
                }
                if(!valid)
                {
                    std::cerr<<"skin \"fonts\" \""<<name<<"\" must be an object of \"regular\", \"bold\", "
                        "\"italic\" and \"boldItalic\" face names\n";
                    continue;
                }
                families[name]=family;
                getRenderer()->getLoader().setFontFamily(name, family);
            }
        }
    }

    // each face's file once: one line for a missing one, however many roles name
    // it; a family's name is its regular face's
    auto exists=[&](const std::string &face, const char *role)
    {
        auto family=families.find(face);
        const std::string file=((family != families.end()) && !family->second.regular.empty())?
            family->second.regular:face;
        const std::string path=paths.getPath(ResourcePaths::Type::Font, file);

        if(fs::exists(path))
            return true;
        if(reported.insert(face).second)
        {
            std::cerr<<role<<" font file not found: "<<path;
            if(std::strcmp(role, "Mono") == 0)
                std::cerr<<" (using "<<m_defaultFont.facename<<")";
            std::cerr<<"\n";
        }
        found=false;
        return false;
    };

    // checked as the config names it, as its atlas is: a config without one keeps
    // skin::Base's compiled default
    if(jsonDoc.HasMember("monoFont"))
    {
        if(!jsonDoc["monoFont"].IsString())
            std::cerr<<"skin \"monoFont\" must be a face name\n";
        else if(exists(jsonDoc["monoFont"].GetString(), "Mono"))
            m_defaultMonoFont.facename=jsonDoc["monoFont"].GetString();
        else
            m_defaultMonoFont.facename=m_defaultFont.facename;
    }

    if(jsonDoc.HasMember("fontFallback"))
    {
        const json::Value &chains=jsonDoc["fontFallback"];

        if(!chains.IsObject())
            std::cerr<<"skin \"fontFallback\" must be an object\n";
        else
        {
            for(const auto &member:chains.GetObject())
            {
                const std::string name=member.name.GetString();
                std::vector<std::string> chain;

                if(name.empty() || name[0] == '_')
                    continue;
                if(!member.value.IsArray())
                {
                    std::cerr<<"skin \"fontFallback\" \""<<name<<"\" must be an array of face names\n";
                    continue;
                }
                for(const json::Value &face:member.value.GetArray())
                {
                    if(face.IsObject() && face.HasMember("face") && face["face"].IsString() &&
                        face.HasMember("file") && face["file"].IsString() &&
                        face.HasMember("unicodeRange") && face["unicodeRange"].IsString())
                    {
                        const std::string link=face["face"].GetString();
                        // A lazy face is declared, not stat'ed or opened by skin
                        // setup. Its first eligible miss (or capture preload)
                        // reports a missing file.
                        if(getRenderer()->getLoader().setGlyphFallbackSource(link,
                            face["file"].GetString(), face["unicodeRange"].GetString()))
                            chain.push_back(link);
                        else
                        {
                            std::cerr<<"Invalid glyph fallback unicodeRange for "<<link<<"\n";
                            found=false;
                        }
                        continue;
                    }
                    if(!face.IsString())
                    {
                        std::cerr<<"skin \"fontFallback\" \""<<name<<"\" must be an array of face names\n";
                        continue;
                    }
                    if(exists(face.GetString(), "Glyph fallback"))
                        chain.emplace_back(face.GetString());
                }
                getRenderer()->getLoader().setGlyphFallback((name == "default")?std::string():name, chain);
            }
        }
    }

    loadDefaultFont();
    return found;
}

// gweni's own text colours in \p Colors (a skin's, or a probe's for their
// names alone), by the names a theme's "textColors" takes.
static std::unordered_map<std::string, gweni::Color*> builtInTextColors(decltype(skin::Base::Colors) &Colors)
{
    return {
        {"WindowTitleActive",&Colors.Window.TitleActive},
        {"WindowTitleInactive",&Colors.Window.TitleInactive},
        {"TreeLines",&Colors.Tree.Lines},
        {"TreeNormal",&Colors.Tree.Normal},
        {"TreeHover",&Colors.Tree.Hover},
        {"TreeSelected",&Colors.Tree.Selected},
        {"TabActiveNormal",&Colors.Tab.Active.Normal},
        {"TabActiveHover",&Colors.Tab.Active.Hover},
        {"TabActiveDown",&Colors.Tab.Active.Down},
        {"TabActiveDisabled",&Colors.Tab.Active.Disabled},
        {"TabInactiveNormal",&Colors.Tab.Inactive.Normal},
        {"TabInactiveHover",&Colors.Tab.Inactive.Hover},
        {"TabInactiveDown",&Colors.Tab.Inactive.Down},
        {"TabInactiveDisabled",&Colors.Tab.Inactive.Disabled},
        {"CategoryHeader",&Colors.Category.Header},
        {"CategoryHeaderClosed",&Colors.Category.Header_Closed},
        {"CategoryLineText",&Colors.Category.Line.Text},
        {"CategoryLineTextHover",&Colors.Category.Line.Text_Hover},
        {"CategoryLineTextSelected",&Colors.Category.Line.Text_Selected},
        {"CategoryLineButton",&Colors.Category.Line.Button},
        {"CategoryLineButtonHover",&Colors.Category.Line.Button_Hover},
        {"CategoryLineButtonSelected",&Colors.Category.Line.Button_Selected},
        {"CategoryLineAltText",&Colors.Category.LineAlt.Text},
        {"CategoryLineAltTextHover",&Colors.Category.LineAlt.Text_Hover},
        {"CategoryLineAltTextSelected",&Colors.Category.LineAlt.Text_Selected},
        {"CategoryLineAltButton",&Colors.Category.LineAlt.Button},
        {"CategoryLineAltButtonHover",&Colors.Category.LineAlt.Button_Hover},
        {"CategoryLineAltButtonSelected",&Colors.Category.LineAlt.Button_Selected},
        {"PropertiesLineNormal",&Colors.Properties.Line_Normal},
        {"PropertiesLineSelected",&Colors.Properties.Line_Selected},
        {"PropertiesLineHover",&Colors.Properties.Line_Hover},
        {"PropertiesColumnNormal",&Colors.Properties.Column_Normal},
        {"PropertiesColumnSelected",&Colors.Properties.Column_Selected},
        {"PropertiesColumnHover",&Colors.Properties.Column_Hover},
        {"PropertiesLabelNormal",&Colors.Properties.Label_Normal},
        {"PropertiesLabelSelected",&Colors.Properties.Label_Selected},
        {"PropertiesLabelHover",&Colors.Properties.Label_Hover},
        {"PropertiesBorder",&Colors.Properties.Border},
        {"PropertiesTitle",&Colors.Properties.Title},
        {"LabelDefault",&Colors.Label.Default},{"LabelBright",&Colors.Label.Bright},
        {"LabelDark",&Colors.Label.Dark},{"LabelHighlight",&Colors.Label.Highlight},
        {"ButtonNormal",&Colors.Button.Normal},{"ButtonHover",&Colors.Button.Hover},
        {"ButtonDown",&Colors.Button.Down},{"ButtonDisabled",&Colors.Button.Disabled},
        {"BreadcrumbText",&Colors.Breadcrumb.Text},{"BreadcrumbCurrentText",&Colors.Breadcrumb.CurrentText},
        {"BreadcrumbDisabledText",&Colors.Breadcrumb.DisabledText},
        {"BreadcrumbSeparator",&Colors.Breadcrumb.Separator},
        {"TooltipText",&Colors.TooltipText},
        {"PlaceholderText",&Colors.PlaceholderText},
        {"ErrorText",&Colors.ErrorText},{"HelperText",&Colors.HelperText},
        {"AxisTagText",&Colors.AxisTagText},
        {"BadgeText",&Colors.BadgeText},
        {"SearchComboRefusedText",&Colors.SearchComboRefusedText},
        {"SearchComboHeaderText",&Colors.SearchComboHeaderText},
        {"CommandPaletteCategoryText",&Colors.CommandPaletteCategoryText},
        {"CommandPaletteShortcutText",&Colors.CommandPaletteShortcutText},
        {"TextBoxInheritedText",&Colors.TextBoxInheritedText},
        {"DragNumberInheritedText",&Colors.DragNumberInheritedText},
        {"KnobInheritedText",&Colors.KnobInheritedText},
        {"SliderInheritedText",&Colors.SliderInheritedText},
        {"ComboBoxInheritedText",&Colors.ComboBoxInheritedText},
        {"ChipNeutralText",&Colors.Chip.Neutral},{"ChipAccentText",&Colors.Chip.Accent},
        {"ChipSuccessText",&Colors.Chip.Success},{"ChipWarningText",&Colors.Chip.Warning},
        {"ChipDangerText",&Colors.Chip.Danger},
        {"ChipPalette0Text",&Colors.Chip.Palette[0]},{"ChipPalette1Text",&Colors.Chip.Palette[1]},
        {"ChipPalette2Text",&Colors.Chip.Palette[2]},{"ChipPalette3Text",&Colors.Chip.Palette[3]},
        {"ChipPalette4Text",&Colors.Chip.Palette[4]},{"ChipPalette5Text",&Colors.Chip.Palette[5]},
        {"ChipPalette6Text",&Colors.Chip.Palette[6]},{"ChipPalette7Text",&Colors.Chip.Palette[7]},
        {"RichTextLink",&Colors.RichText.Link},{"RichTextLinkHover",&Colors.RichText.LinkHover},
        {"CodeLineNumber",&Colors.CodeEditor.LineNumber},
        {"CodeLineNumberCurrent",&Colors.CodeEditor.LineNumberCurrent},
        {"ChartAxisText",&Colors.Chart.AxisText},{"ChartMarkerText",&Colors.Chart.MarkerText},
        {"CodePlain",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Plain)]},
        {"CodeKeyword",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Keyword)]},
        {"CodeString",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::String)]},
        {"CodeNumber",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Number)]},
        {"CodeComment",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Comment)]},
        {"CodeKey",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Key)]},
        {"CodePunctuation",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Punctuation)]},
        {"CodeHeading",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Heading)]},
        {"CodeEmphasis",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Emphasis)]},
        {"CodeStrong",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Strong)]},
        {"CodeCode",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Code)]},
        {"CodeLink",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Link)]},
        {"CodeTemplate",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Template)]},
        {"CodeAdded",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Added)]},
        {"CodeRemoved",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Removed)]},
        {"CodeHunk",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Hunk)]},
        {"CodeMeta",&Colors.CodeEditor.Tokens[static_cast<size_t>(text::TokenKind::Meta)]},
        {"TimelineAxisText",&Colors.Timeline.AxisText},{"TimelineCaptionText",&Colors.Timeline.CaptionText},
        {"KnobValueText",&Colors.Knob.ValueText},{"KnobCaptionText",&Colors.Knob.CaptionText},
        {"CurveEditorTickText",&Colors.CurveEditor.TickText},
        {"HexViewAddress",&Colors.HexView.Address},{"HexViewByte",&Colors.HexView.Byte},
        {"HexViewZeroByte",&Colors.HexView.ZeroByte},{"HexViewAscii",&Colors.HexView.Ascii},
        {"HexViewNonPrintable",&Colors.HexView.NonPrintable},{"HexViewPreviewName",&Colors.HexView.PreviewName},
        {"HexViewPreview",&Colors.HexView.Preview},
        {"TerminalForeground",&Colors.Terminal.Foreground},{"TerminalBackground",&Colors.Terminal.Background},
        {"TerminalCursor",&Colors.Terminal.Cursor},{"TerminalCursorText",&Colors.Terminal.CursorText},
        {"TerminalSelection",&Colors.Terminal.Selection},
        {"TerminalBlack",&Colors.Terminal.Ansi[0]},{"TerminalRed",&Colors.Terminal.Ansi[1]},
        {"TerminalGreen",&Colors.Terminal.Ansi[2]},{"TerminalYellow",&Colors.Terminal.Ansi[3]},
        {"TerminalBlue",&Colors.Terminal.Ansi[4]},{"TerminalMagenta",&Colors.Terminal.Ansi[5]},
        {"TerminalCyan",&Colors.Terminal.Ansi[6]},{"TerminalWhite",&Colors.Terminal.Ansi[7]},
        {"TerminalBrightBlack",&Colors.Terminal.Ansi[8]},{"TerminalBrightRed",&Colors.Terminal.Ansi[9]},
        {"TerminalBrightGreen",&Colors.Terminal.Ansi[10]},{"TerminalBrightYellow",&Colors.Terminal.Ansi[11]},
        {"TerminalBrightBlue",&Colors.Terminal.Ansi[12]},{"TerminalBrightMagenta",&Colors.Terminal.Ansi[13]},
        {"TerminalBrightCyan",&Colors.Terminal.Ansi[14]},{"TerminalBrightWhite",&Colors.Terminal.Ansi[15]},
        {"SelectableNormal",&Colors.Selectable.Normal},{"SelectableHover",&Colors.Selectable.Hover},
        {"SelectableSelected",&Colors.Selectable.Selected},{"SelectableDisabled",&Colors.Selectable.Disabled},
        {"NavItemText",&Colors.NavigationItem.Normal},
        {"NavItemSelectedText",&Colors.NavigationItem.Selected},
        {"NavItemDisabledText",&Colors.NavigationItem.Disabled},
        {"SegmentNormal",&Colors.SegmentedButton.Normal},{"SegmentHover",&Colors.SegmentedButton.Hover},
        {"SegmentSelected",&Colors.SegmentedButton.Selected},{"SegmentDisabled",&Colors.SegmentedButton.Disabled},
        {"SegmentCheck",&Colors.SegmentedButton.Check},
        {"StepperTitle",&Colors.Stepper.Title},{"StepperTitleCurrent",&Colors.Stepper.TitleCurrent},
        {"StepperTitleDisabled",&Colors.Stepper.TitleDisabled},{"StepperSubtitle",&Colors.Stepper.Subtitle},
        {"StepperErrorText",&Colors.Stepper.Error},{"StepperNumber",&Colors.Stepper.Number},
        {"CollapsiblePanelTitle",&Colors.CollapsiblePanel.Title},
        {"CollapsiblePanelTitleDisabled",&Colors.CollapsiblePanel.TitleDisabled},
        {"CollapsiblePanelDescription",&Colors.CollapsiblePanel.Description},
        {"CollapsiblePanelChevron",&Colors.CollapsiblePanel.Chevron},
        {"CollapsiblePanelChevronDisabled",&Colors.CollapsiblePanel.ChevronDisabled},
        {"CalendarDayText",&Colors.Calendar.Day},{"CalendarOtherMonthText",&Colors.Calendar.OtherMonth},
        {"CalendarDisabledText",&Colors.Calendar.Disabled},{"CalendarSelectedText",&Colors.Calendar.Selected},
        {"CalendarTodayText",&Colors.Calendar.Today},{"CalendarWeekdayText",&Colors.Calendar.Weekday},
        {"CalendarTitleText",&Colors.Calendar.Title},
        {"ToastText",&Colors.Toast.Text},{"ToastInfo",&Colors.Toast.Info},
        {"ToastPositive",&Colors.Toast.Positive},{"ToastWarning",&Colors.Toast.Warning},
        {"ToastNegative",&Colors.Toast.Negative},
        {"TreeTableExpander",&Colors.TreeTable.Expander},
        {"TreeTableExpanderHover",&Colors.TreeTable.ExpanderHover},
        {"TreeTableExpanderDisabled",&Colors.TreeTable.ExpanderDisabled},
        {"DateEditButton",&Colors.DateEdit.Button},
        {"DateEditButtonHover",&Colors.DateEdit.ButtonHover},
        {"DateEditButtonDisabled",&Colors.DateEdit.ButtonDisabled},
        {"TreeTablePlaceholderText",&Colors.TreeTable.Placeholder},
    };
}

std::unordered_map<std::string, gweni::Color*> TexturedSkin::textColorRegistry()
{
    std::unordered_map<std::string, gweni::Color*> registry=builtInTextColors(Colors);

    // the app's (themeEntries.h), after gweni's own; addTextColor() gives no
    // app entry a gweni name
    for(internal::AppTextColor *entry:internal::appTextColors())
        registry.emplace(entry->name, &entry->value);
    return registry;
}

bool internal::isBuiltInTextColorName(const std::string &name)
{
    static decltype(skin::Base::Colors) probe;
    static const std::unordered_map<std::string, gweni::Color*> names=builtInTextColors(probe);

    return names.count(name) != 0;
}

// Apply an external theme: a "surfaces" object (name -> {top,bottom,border arrays,
// radius, borderWidth}) overriding tokyonight surfaces, a "textColors" object
// (name -> [r,g,b(,a)]) overriding control text colors, and a "metrics" object
// (name -> integer) overriding the skin's sizes. Anything omitted keeps its
// compiled default, unless "strict" is true: then every surface colour field and
// text colour starts as colors::Missing, so only what the theme sets shows its
// colour, and one line per kind on stderr lists what it did not set.
void TexturedSkin::loadTheme(const json::Value &jsonTheme)
{
    using namespace tokyonight;

    // Every rejected value is reported on stderr with a "theme " prefix and keeps
    // its compiled default (its magenta when strict); the rest of the theme still
    // applies.

    // dst is only written once the whole array is valid, so a colour is never
    // partly applied; returns whether it was. context names the value, e.g.
    // surface "ButtonNormal": "top".
    auto toColor=[](const json::Value &arr, gweni::Color &dst, const std::string &context)
    {
        bool valid=arr.IsArray() && (arr.Size() == 3 || arr.Size() == 4);

        for(rapidjson::SizeType i=0; valid && i < arr.Size(); ++i)
            valid=arr[i].IsInt() && arr[i].GetInt() >= 0 && arr[i].GetInt() <= 255;

        if(!valid)
        {
            std::cerr<<"theme "<<context<<" must be an array of 3-4 integers 0-255\n";
            return false;
        }
        dst=gweni::Color((uint8_t)arr[0].GetInt(), (uint8_t)arr[1].GetInt(),
            (uint8_t)arr[2].GetInt(), arr.Size() == 4 ? (uint8_t)arr[3].GetInt() : 255);
        return true;
    };

    auto toFloat=[](const json::Value &v, float &dst, const std::string &context)
    {
        if(!v.IsNumber())
        {
            std::cerr<<"theme "<<context<<" must be a number\n";
            return;
        }
        dst=v.GetFloat();
    };

    // Keys starting with '_' (such as "_comment") are documentation, not values.
    auto isComment=[](const json::Value &name)
    {
        return name.GetStringLength() > 0 && name.GetString()[0] == '_';
    };

    std::unordered_map<std::string, gweni::Color*> textMap=textColorRegistry();
    bool strict=false;

    if(jsonTheme.HasMember("strict"))
    {
        if(jsonTheme["strict"].IsBool())
            strict=jsonTheme["strict"].GetBool();
        else
            std::cerr<<"theme \"strict\" must be a boolean\n";
    }

    // Strict: preset every colour the theme can set, so the loops below leave
    // magenta exactly where the file is silent (per field: a surface given only
    // top and bottom keeps a magenta border). radius and borderWidth are not
    // colours and keep their compiled values.
    if(strict)
    {
        setAllSurfacesMissing();

        for(auto &entry:textMap)
            *entry.second=colors::Missing;
    }

    // What the theme wrote: "Surface.field" for the surfaces' colour fields, the
    // name for text colours. Only read for the strict summary.
    std::set<std::string> surfaceFieldsSet;
    std::set<std::string> textColorsSet;

    if(jsonTheme.HasMember("surfaces"))
    {
        const json::Value &surfaces=jsonTheme["surfaces"];

        if(!surfaces.IsObject())
            std::cerr<<"theme \"surfaces\" must be an object\n";
        else
        {
            std::unordered_map<std::string, Surface*> &reg=surfaceRegistry();

            for(const auto &member:surfaces.GetObject())
            {
                if(isComment(member.name))
                    continue;

                std::string name=member.name.GetString();
                std::string context="surface \""+name+"\"";
                auto iter=reg.find(name);

                if(iter == reg.end())
                {
                    std::cerr<<"theme "<<context<<" is not a known surface\n";
                    continue;
                }
                if(!member.value.IsObject())
                {
                    std::cerr<<"theme "<<context<<" must be an object\n";
                    continue;
                }

                Surface &s=*iter->second;
                const json::Value &v=member.value;

                const std::pair<const char *, gweni::Color Surface::*> fields[]={
                    {"top", &Surface::top}, {"bottom", &Surface::bottom}, {"border", &Surface::border}};

                for(const auto &field:fields)
                {
                    if(v.HasMember(field.first)
                        && toColor(v[field.first], s.*field.second, context+": \""+field.first+"\""))
                        surfaceFieldsSet.insert(name+"."+field.first);
                }
                if(v.HasMember("radius"))      toFloat(v["radius"], s.radius, context+": \"radius\"");
                if(v.HasMember("borderWidth")) toFloat(v["borderWidth"], s.borderWidth, context+": \"borderWidth\"");
            }
        }
    }

    if(jsonTheme.HasMember("textColors"))
    {
        const json::Value &textColors=jsonTheme["textColors"];

        if(!textColors.IsObject())
            std::cerr<<"theme \"textColors\" must be an object\n";
        else
        {
            for(const auto &member:textColors.GetObject())
            {
                if(isComment(member.name))
                    continue;

                std::string name=member.name.GetString();
                std::string context="textColor \""+name+"\"";
                auto iter=textMap.find(name);

                if(iter == textMap.end())
                    std::cerr<<"theme "<<context<<" is not a known text color\n";
                else if(toColor(member.value, *iter->second, context))
                    textColorsSet.insert(name);
            }
        }
    }

    // "metrics": name -> an integer, the skin's sizes (skin::Base::Metrics).
    // Strict mode leaves them alone: it marks unset colours, and a size has no
    // magenta to show.
    if(jsonTheme.HasMember("metrics"))
    {
        const json::Value &metrics=jsonTheme["metrics"];

        if(!metrics.IsObject())
            std::cerr<<"theme \"metrics\" must be an object\n";
        else
        {
            // name -> where it goes and the range it must be in.
            const std::unordered_map<std::string, MetricEntry> metricMap=metricRegistry();

            for(const auto &member:metrics.GetObject())
            {
                if(isComment(member.name))
                    continue;

                std::string name=member.name.GetString();
                std::string context="metric \""+name+"\"";
                auto iter=metricMap.find(name);

                if(iter == metricMap.end())
                {
                    std::cerr<<"theme "<<context<<" is not a known metric\n";
                    continue;
                }

                const MetricEntry &entry=iter->second;

                if(!member.value.IsInt() || member.value.GetInt() < entry.minimum
                    || member.value.GetInt() > entry.maximum)
                {
                    std::cerr<<"theme "<<context<<" must be an integer "<<entry.minimum
                        <<"-"<<entry.maximum<<"\n";
                    continue;
                }

                *entry.value=member.value.GetInt();
            }
        }
    }

    if(strict)
        reportStrictTheme(surfaceFieldsSet, textColorsSet);
}

// One stderr line per kind naming, sorted, what a strict theme left magenta: a
// surface with none of its colour fields set by its bare name, one with some of
// them as "Name.field" for each one missing. A theme that sets everything gets
// one line saying so, so it is clear strict mode is on.
void TexturedSkin::reportStrictTheme(const std::set<std::string> &surfaceFieldsSet,
    const std::set<std::string> &textColorsSet)
{
    static const char *const fields[]={"top", "bottom", "border"};

    std::vector<std::string> surfaceNames;
    std::vector<std::string> textNames;

    for(const auto &entry:tokyonight::surfaceRegistry())
        surfaceNames.push_back(entry.first);
    for(const auto &entry:textColorRegistry())
        textNames.push_back(entry.first);
    std::sort(surfaceNames.begin(), surfaceNames.end());
    std::sort(textNames.begin(), textNames.end());

    std::vector<std::string> surfaceGaps;
    size_t surfacesNotSet=0;

    for(const std::string &name:surfaceNames)
    {
        std::vector<std::string> missing;

        for(const char *field:fields)
        {
            if(surfaceFieldsSet.count(name+"."+field) == 0)
                missing.push_back(name+"."+field);
        }

        if(missing.empty())
            continue;

        ++surfacesNotSet;
        if(missing.size() == std::size(fields))
            surfaceGaps.push_back(name);
        else
            surfaceGaps.insert(surfaceGaps.end(), missing.begin(), missing.end());
    }

    std::vector<std::string> textGaps;

    for(const std::string &name:textNames)
    {
        if(textColorsSet.count(name) == 0)
            textGaps.push_back(name);
    }

    if(surfaceGaps.empty() && textGaps.empty())
    {
        std::cerr<<"theme strict: all "<<surfaceNames.size()<<" surfaces and "
            <<textNames.size()<<" text colors set\n";
        return;
    }

    auto report=[](const char *kind, size_t notSet, size_t total, const std::vector<std::string> &gaps)
    {
        std::cerr<<"theme strict: ";

        if(gaps.empty())
        {
            std::cerr<<"all "<<total<<" "<<kind<<" set\n";
            return;
        }

        std::cerr<<notSet<<" of "<<total<<" "<<kind<<" not set: ";
        for(size_t i=0; i < gaps.size(); ++i)
            std::cerr<<(i?", ":"")<<gaps[i];
        std::cerr<<"\n";
    };

    report("surfaces", surfacesNotSet, surfaceNames.size(), surfaceGaps);
    report("text colors", textGaps.size(), textNames.size(), textGaps);
}

std::unordered_map<std::string, TexturedSkin::MetricEntry> TexturedSkin::metricRegistry()
{
    return {
        {"ScrollBarThickness", {&Metrics.ScrollBarThickness, 6, 64}},
        {"MarkdownBlockSpacing", {&Metrics.MarkdownBlockSpacing, 0, 64}},
        {"MarkdownTightSpacing", {&Metrics.MarkdownTightSpacing, 0, 64}},
        {"MarkdownListIndent", {&Metrics.MarkdownListIndent, 0, 128}},
        {"MarkdownHeading1", {&Metrics.MarkdownHeading1, 6, 96}},
        {"MarkdownHeading2", {&Metrics.MarkdownHeading2, 6, 96}},
        {"MarkdownHeading3", {&Metrics.MarkdownHeading3, 6, 96}},
        {"MarkdownHeading4", {&Metrics.MarkdownHeading4, 6, 96}},
        {"MarkdownHeading5", {&Metrics.MarkdownHeading5, 6, 96}},
        {"MarkdownHeading6", {&Metrics.MarkdownHeading6, 6, 96}},
        {"ControlHeight", {&Metrics.ControlHeight, 8, 96}},
        {"HeaderHeight", {&Metrics.HeaderHeight, 8, 128}},
    };
}

bool TexturedSkin::ThemeValues::operator==(const ThemeValues &other) const
{
    if(surfaces.size() != other.surfaces.size())
        return false;

    for(auto a=surfaces.begin(), b=other.surfaces.begin(); a != surfaces.end(); ++a, ++b)
    {
        const tokyonight::Surface &s=a->second;
        const tokyonight::Surface &t=b->second;

        if((a->first != b->first) || !(s.top == t.top) || !(s.bottom == t.bottom)
            || !(s.border == t.border) || (s.radius != t.radius) || (s.borderWidth != t.borderWidth))
            return false;
    }
    return (textColors == other.textColors) && (metrics == other.metrics);
}

TexturedSkin::ThemeValues TexturedSkin::captureTheme()
{
    ThemeValues values;

    for(const auto &entry:tokyonight::surfaceRegistry())
        values.surfaces.emplace(entry.first, *entry.second);
    for(const auto &entry:textColorRegistry())
        values.textColors.emplace(entry.first, *entry.second);
    for(const auto &entry:metricRegistry())
        values.metrics.emplace(entry.first, *entry.second.value);
    return values;
}

void TexturedSkin::applyTheme(const ThemeValues &values)
{
    std::unordered_map<std::string, tokyonight::Surface*> &surfaces=tokyonight::surfaceRegistry();
    std::unordered_map<std::string, gweni::Color*> textColors=textColorRegistry();
    std::unordered_map<std::string, MetricEntry> metrics=metricRegistry();

    for(const auto &entry:values.surfaces)
    {
        auto iter=surfaces.find(entry.first);

        if(iter != surfaces.end())
            *iter->second=entry.second;
    }
    for(const auto &entry:values.textColors)
    {
        auto iter=textColors.find(entry.first);

        if(iter != textColors.end())
            *iter->second=entry.second;
    }
    for(const auto &entry:values.metrics)
    {
        auto iter=metrics.find(entry.first);

        if(iter != metrics.end())
            *iter->second.value=std::clamp(entry.second, iter->second.minimum, iter->second.maximum);
    }
}

namespace
{

typedef rapidjson::Writer<rapidjson::StringBuffer> JsonWriter;

//! One value written by rapidjson's Writer, compact: "[1,2,3]", "\"name\"".
template<typename Write>
std::string compactJson(Write write)
{
    rapidjson::StringBuffer buffer;
    JsonWriter writer(buffer);

    write(writer);
    return buffer.GetString();
}

//! [r,g,b], or [r,g,b,a] when not opaque: what loadTheme()'s toColor reads.
void writeColor(JsonWriter &writer, const gweni::Color &color)
{
    writer.StartArray();
    writer.Int(color.r);
    writer.Int(color.g);
    writer.Int(color.b);
    if(color.a != 255)
        writer.Int(color.a);
    writer.EndArray();
}

//! A whole number as an integer (6, not 6.0), anything else as the shortest
//! double that reads back as the same float.
void writeNumber(JsonWriter &writer, float value)
{
    if((value == std::floor(value)) && (std::fabs(value) < 1.0e9f))
        writer.Int((int)value);
    else
        writer.Double(value);
}

std::string jsonString(const std::string &text)
{
    return compactJson([&](JsonWriter &writer) { writer.String(text.c_str(), (rapidjson::SizeType)text.size()); });
}

//! One section of a theme, "name": { "member": value, ... }, its members one
//! a line, at the indents themeJson() writes.
void writeSection(std::ostringstream &out, const char *name,
    const std::vector<std::pair<std::string, std::string>> &members, bool last)
{
    out<<"    "<<jsonString(name)<<":\n    {\n";
    for(size_t i=0; i < members.size(); ++i)
        out<<"        "<<jsonString(members[i].first)<<": "<<members[i].second<<((i+1 < members.size())?",":"")<<"\n";
    out<<"    }"<<(last?"":",")<<"\n";
}

//! Where a skin config's "theme" object is, read by rapidjson's SAX Reader
//! with the stream's offsets: the object from its '{' to just past its '}',
//! and the root's closing '}'.
struct ThemeSpan: rapidjson::BaseReaderHandler<rapidjson::UTF8<>, ThemeSpan>
{
    explicit ThemeSpan(const rapidjson::StringStream &stream): m_stream(stream) {}

    bool Default()
    {
        if((depth == 0) && !started)
            rootIsObject=false;
        started=true;
        valueAtRoot();
        return true;
    }
    bool StartObject()
    {
        if((depth == 0) && !started)
            rootIsObject=true;
        started=true;
        if((depth == 1) && nextIsTheme)
        {
            themeStart=m_stream.Tell()-1;
            inTheme=true;
            nextIsTheme=false;
        }
        ++depth;
        return true;
    }
    bool EndObject(rapidjson::SizeType)
    {
        --depth;
        if(inTheme && (depth == 1))
        {
            themeEnd=m_stream.Tell();
            inTheme=false;
        }
        if(depth == 0)
            rootEnd=m_stream.Tell()-1;
        return true;
    }
    bool StartArray()
    {
        Default();
        ++depth;
        return true;
    }
    bool EndArray(rapidjson::SizeType)
    {
        --depth;
        return true;
    }
    bool Key(const char *str, rapidjson::SizeType length, bool)
    {
        if(depth == 1)
        {
            const std::string key(str, length);

            rootKeys.insert(key);
            nextIsTheme=(key == "theme");
            if(nextIsTheme)
                themeNotObject=false;
        }
        return true;
    }

    //! A value that is not an object in the "theme" member.
    void valueAtRoot()
    {
        if((depth == 1) && nextIsTheme)
        {
            themeNotObject=true;
            nextIsTheme=false;
        }
    }

    const rapidjson::StringStream &m_stream;
    int depth=0;
    bool started=false;
    bool rootIsObject=false;
    bool nextIsTheme=false;
    bool inTheme=false;
    bool themeNotObject=false;
    size_t themeStart=std::string::npos;
    size_t themeEnd=std::string::npos;
    size_t rootEnd=std::string::npos;
    std::set<std::string> rootKeys;
};

//! \p text with every line after the first prefixed by \p indent, and its
//! newlines \r\n when \p crlf.
std::string indentLines(const std::string &text, const std::string &indent, bool crlf)
{
    std::string out;

    for(char c:text)
    {
        if(c == '\n')
        {
            out+=crlf?"\r\n":"\n";
            out+=indent;
        }
        else
            out+=c;
    }
    return out;
}

//! The whole file at \p path in \p text. Returns false, setting \p error,
//! if it cannot be read; \p exists says whether there is a file there.
bool readWholeFile(const std::string &path, std::string &text, bool &exists, std::string &error)
{
    exists=false;

    bool isDirectory=false;

    try { isDirectory=fs::is_directory(path); } catch(...) {}

    if(isDirectory)
    {
        exists=true;
        error=strerror(EISDIR);
        return false;
    }

    std::ifstream file(path, std::ios::binary);

    if(!file)
    {
        error=strerror(errno);
        return false;
    }
    exists=true;

    std::ostringstream content;

    content<<file.rdbuf();
    if(file.bad())
    {
        error="read error";
        return false;
    }
    text=content.str();
    return true;
}

bool isStandaloneThemeKey(const std::string &key)
{
    return (key == "surfaces") || (key == "textColors") || (key == "metrics") || (key == "strict")
        || (!key.empty() && (key[0] == '_'));
}

}//namespace

std::string TexturedSkin::themeJson(const std::string &comment)
{
    const ThemeValues values=captureTheme();
    std::vector<std::pair<std::string, std::string>> surfaces;
    std::vector<std::pair<std::string, std::string>> textColors;
    std::vector<std::pair<std::string, std::string>> metrics;

    for(const auto &entry:values.surfaces)
    {
        const tokyonight::Surface &s=entry.second;

        surfaces.emplace_back(entry.first, compactJson([&](JsonWriter &writer)
        {
            writer.StartObject();
            writer.Key("top");
            writeColor(writer, s.top);
            writer.Key("bottom");
            writeColor(writer, s.bottom);
            writer.Key("border");
            writeColor(writer, s.border);
            writer.Key("radius");
            writeNumber(writer, s.radius);
            writer.Key("borderWidth");
            writeNumber(writer, s.borderWidth);
            writer.EndObject();
        }));
    }
    for(const auto &entry:values.textColors)
        textColors.emplace_back(entry.first, compactJson([&](JsonWriter &writer) { writeColor(writer, entry.second); }));
    for(const auto &entry:values.metrics)
        metrics.emplace_back(entry.first, compactJson([&](JsonWriter &writer) { writer.Int(entry.second); }));

    std::ostringstream out;

    out<<"{\n";
    if(!comment.empty())
        out<<"    \"_comment\": "<<jsonString(comment)<<",\n";
    writeSection(out, "surfaces", surfaces, false);
    writeSection(out, "textColors", textColors, false);
    writeSection(out, "metrics", metrics, true);
    out<<"}";
    return out.str();
}

bool TexturedSkin::replaceTheme(const std::string &document, const std::string &theme,
    std::string &result, std::string &error)
{
    if(document.find_first_not_of(" \t\r\n") == std::string::npos)
    {
        result=theme+"\n";
        return true;
    }

    rapidjson::StringStream stream(document.c_str());
    ThemeSpan span(stream);
    rapidjson::Reader reader;

    if(!reader.Parse(stream, span))
    {
        error=std::string("parse error at offset ")+std::to_string(reader.GetErrorOffset())+": "
            +json::GetParseError_En(reader.GetParseErrorCode());
        return false;
    }
    if(!span.rootIsObject)
    {
        error="not a JSON object";
        return false;
    }
    if(span.themeNotObject && (span.themeStart == std::string::npos))
    {
        error="its \"theme\" is not an object";
        return false;
    }

    const bool crlf=document.find("\r\n") != std::string::npos;
    const bool standalone=(span.rootKeys.count("theme") == 0)
        && std::all_of(span.rootKeys.begin(), span.rootKeys.end(), isStandaloneThemeKey);

    if(standalone)
    {
        result=indentLines(theme, "", crlf)+(crlf?"\r\n":"\n");
        return true;
    }

    if(span.themeStart != std::string::npos)
    {
        // the theme's lines take the indent of the line its '{' is on
        const size_t lineStart=document.rfind('\n', span.themeStart);
        const size_t from=(lineStart == std::string::npos)?0:lineStart+1;
        const size_t indentEnd=document.find_first_not_of(" \t", from);
        const std::string indent=document.substr(from, indentEnd-from);

        result=document.substr(0, span.themeStart)+indentLines(theme, indent, crlf)
            +document.substr(span.themeEnd);
        return true;
    }

    // a skin config with no theme: one more member, after its last
    const size_t lastValueEnd=document.find_last_not_of(" \t\r\n", span.rootEnd-1)+1;
    const std::string newline=crlf?"\r\n":"\n";

    result=document.substr(0, lastValueEnd)+(span.rootKeys.empty()?"":",")+newline
        +"    \"theme\":"+newline+"    "+indentLines(theme, "    ", crlf)+newline
        +document.substr(span.rootEnd);
    return true;
}

bool TexturedSkin::loadThemeFile(const std::string &path)
{
    std::string text;
    std::string error;
    bool exists;

    if(!readWholeFile(path, text, exists, error))
    {
        std::cerr<<"Unable to open theme file "<<path<<": "<<error<<"\n";
        return false;
    }

    json::Document document;

    document.Parse(text.c_str(), text.size());
    if(document.HasParseError())
    {
        std::cerr<<"Theme parse error in "<<path<<" (offset "<<document.GetErrorOffset()<<"): "
            <<json::GetParseError_En(document.GetParseError())<<"\n";
        return false;
    }
    if(!document.IsObject())
    {
        std::cerr<<"Theme file "<<path<<" is not a JSON object\n";
        return false;
    }
    if(document.HasMember("theme"))
    {
        if(!document["theme"].IsObject())
        {
            std::cerr<<"Theme file "<<path<<": its \"theme\" must be an object\n";
            return false;
        }
        loadTheme(document["theme"]);
    }
    else
        loadTheme(document);
    return true;
}

bool TexturedSkin::saveThemeFile(const std::string &path)
{
    std::string document;
    std::string error;
    bool exists;

    if(!readWholeFile(path, document, exists, error) && exists)
    {
        std::cerr<<"Unable to read theme file "<<path<<": "<<error<<"\n";
        return false;
    }

    // the theme's own "_comment" is kept
    std::string comment;

    if(exists && (document.find_first_not_of(" \t\r\n") != std::string::npos))
    {
        json::Document parsed;

        parsed.Parse(document.c_str(), document.size());
        if(!parsed.HasParseError() && parsed.IsObject())
        {
            const json::Value *theme=&parsed;

            if(parsed.HasMember("theme") && parsed["theme"].IsObject())
                theme=&parsed["theme"];
            if(theme->HasMember("_comment") && (*theme)["_comment"].IsString())
                comment=(*theme)["_comment"].GetString();
        }
    }

    std::string result;

    if(!replaceTheme(exists?document:std::string(), themeJson(comment), result, error))
    {
        std::cerr<<"Unable to save the theme into "<<path<<": "<<error<<"\n";
        return false;
    }

    std::ofstream file(path, std::ios::binary|std::ios::trunc);

    file<<result;
    file.close();
    if(!file)
    {
        std::cerr<<"Unable to write theme file "<<path<<": "<<strerror(errno)<<"\n";
        return false;
    }
    return true;
}

// Tokyo Night text/line colors. These drive the control text colors (controls
// read getSkin()->Colors.*), independent of the SDF surface fills in the
// renderers. Set in code so the theme is the project default regardless of the
// (placeholder) colors in DefaultSkin.json.
void TexturedSkin::setThemeColors()
{
    internal::resetAppTextColors();
    using namespace tokyonight;
    const gweni::Color White(0xff, 0xff, 0xff);

    Colors.Window.TitleActive=Fg;
    Colors.Window.TitleInactive=Muted;

    Colors.Label.Default=Fg;
    Colors.Label.Bright=White;
    Colors.Label.Dark=Muted;
    Colors.Label.Highlight=Blue;

    Colors.Tree.Lines=Muted;
    Colors.Tree.Normal=Fg;
    Colors.Tree.Hover=Cyan;
    Colors.Tree.Selected=Blue;

    Colors.Button.Normal=Fg;
    Colors.Button.Hover=White;
    Colors.Button.Down=Fg;
    Colors.Button.Disabled=Muted;

    Colors.Breadcrumb.Text=Blue;
    Colors.Breadcrumb.CurrentText=Fg;
    Colors.Breadcrumb.DisabledText=Muted;
    Colors.Breadcrumb.Separator=Muted;

    Colors.Tab.Active.Normal=Fg;
    Colors.Tab.Active.Hover=Fg;
    Colors.Tab.Active.Down=Fg;
    Colors.Tab.Active.Disabled=Muted;
    Colors.Tab.Inactive.Normal=FgDark;
    Colors.Tab.Inactive.Hover=Fg;
    Colors.Tab.Inactive.Down=Fg;
    Colors.Tab.Inactive.Disabled=Muted;

    Colors.Category.Header=Fg;
    Colors.Category.Header_Closed=FgDark;
    Colors.Category.Line.Text=FgDark;
    Colors.Category.Line.Text_Hover=Fg;
    Colors.Category.Line.Text_Selected=White;
    Colors.Category.Line.Button=Surf;
    Colors.Category.Line.Button_Hover=SurfHover;
    Colors.Category.Line.Button_Selected=Blue;
    Colors.Category.LineAlt.Text=FgDark;
    Colors.Category.LineAlt.Text_Hover=Fg;
    Colors.Category.LineAlt.Text_Selected=White;
    Colors.Category.LineAlt.Button=Surf;
    Colors.Category.LineAlt.Button_Hover=SurfHover;
    Colors.Category.LineAlt.Button_Selected=Blue;

    // a PropertyRow's separator and bottom line: muted at rest, lifted while
    // the row is hovered, blue while its value is edited
    Colors.Properties.Line_Normal=BgHighlight;
    Colors.Properties.Line_Selected=DarkBlue;
    Colors.Properties.Line_Hover=tokyonight::Line;
    Colors.Properties.Column_Normal=FgDark;
    Colors.Properties.Column_Selected=Fg;
    Colors.Properties.Column_Hover=Cyan;
    Colors.Properties.Label_Normal=Fg;
    Colors.Properties.Label_Selected=White;
    Colors.Properties.Label_Hover=Cyan;
    Colors.Properties.Border=BgHighlight;
    Colors.Properties.Title=Fg;

    Colors.TooltipText=Fg;
    Colors.PlaceholderText=Muted;
    // a TextBox's message line: its error in the theme's red, its helper
    // text dimmer than its typed text
    Colors.ErrorText=Red;
    Colors.HelperText=FgDark;
    Colors.AxisTagText=BgDark;
    // a Badge's count, dark on its red bubble as an axis tag's letter
    Colors.BadgeText=BgDark;
    // a refused free-text value in a SearchComboBox's field
    Colors.SearchComboRefusedText=tokyonight::Red;
    // a CommandPalette row's category and shortcut, dimmer than its label
    Colors.SearchComboHeaderText=FgDark;
    Colors.CommandPaletteCategoryText=FgDark;
    Colors.CommandPaletteShortcutText=Muted;
    // an inherited value (ValueEditor::setInherited): dimmer than its own text
    const gweni::Color inherited(0x82, 0x8b, 0xb8);

    Colors.TextBoxInheritedText=inherited;
    Colors.DragNumberInheritedText=inherited;
    Colors.KnobInheritedText=inherited;
    Colors.SliderInheritedText=inherited;
    Colors.ComboBoxInheritedText=inherited;
    // a Chip's text is its tone's or palette entry's full colour (its fill and
    // border are that colour faded into the background)
    Colors.Chip.Neutral=FgDark;
    Colors.Chip.Accent=tokyonight::Blue;
    Colors.Chip.Success=tokyonight::Green;
    Colors.Chip.Warning=tokyonight::Yellow;
    Colors.Chip.Danger=tokyonight::Red;
    Colors.Chip.Palette[0]=tokyonight::Blue;
    Colors.Chip.Palette[1]=tokyonight::Cyan;
    Colors.Chip.Palette[2]=tokyonight::Green;
    Colors.Chip.Palette[3]=tokyonight::Yellow;
    Colors.Chip.Palette[4]=tokyonight::Orange;
    Colors.Chip.Palette[5]=tokyonight::Red;
    Colors.Chip.Palette[6]=tokyonight::Magenta;
    Colors.Chip.Palette[7]=gweni::Color(0x73, 0xda, 0xca);
    Colors.Toast.Text=Fg;
    Colors.Toast.Info=Blue;
    Colors.Toast.Positive=Green;
    Colors.Toast.Warning=Yellow;
    Colors.Toast.Negative=Red;
    // a TreeTable's chevron as a TreeNode toggle's
    Colors.TreeTable.Expander=FgDark;
    Colors.TreeTable.ExpanderHover=Fg;
    Colors.TreeTable.ExpanderDisabled=Muted;
    // a DateEdit's chevron as a ComboBox's arrow
    Colors.DateEdit.Button=FgDark;
    Colors.DateEdit.ButtonHover=Fg;
    Colors.DateEdit.ButtonDisabled=Muted;
    // a lazy node's "Loading…" row, dimmer than a row's own text
    Colors.TreeTable.Placeholder=Muted;
    // a RichText's links: the accent, lifted to cyan while hovered
    Colors.RichText.Link=tokyonight::Blue;
    Colors.RichText.LinkHover=tokyonight::Cyan;
    // a CodeEditor's line numbers, the caret's line's lifted
    Colors.CodeEditor.LineNumber=gweni::Color(0x3b, 0x42, 0x61);
    Colors.CodeEditor.LineNumberCurrent=gweni::Color(0x73, 0x7a, 0xa2);
    // a Chart's tick labels are secondary text, its markers' captions primary
    Colors.Chart.AxisText=FgDark;
    Colors.Chart.MarkerText=Fg;
    // a CodeEditor's token kinds, after Tokyo Night's own highlighting
    {
        using text::TokenKind;
        auto &code=Colors.CodeEditor;

        code.Tokens[static_cast<size_t>(TokenKind::Plain)]=Fg;
        code.Tokens[static_cast<size_t>(TokenKind::Keyword)]=Magenta;
        code.Tokens[static_cast<size_t>(TokenKind::String)]=Green;
        code.Tokens[static_cast<size_t>(TokenKind::Number)]=Orange;
        code.Tokens[static_cast<size_t>(TokenKind::Comment)]=Muted;
        code.Tokens[static_cast<size_t>(TokenKind::Key)]=Blue;
        code.Tokens[static_cast<size_t>(TokenKind::Punctuation)]=gweni::Color(0x89, 0xdd, 0xff);
        code.Tokens[static_cast<size_t>(TokenKind::Heading)]=Cyan;
        code.Tokens[static_cast<size_t>(TokenKind::Emphasis)]=gweni::Color(0x9d, 0x7c, 0xd8);
        code.Tokens[static_cast<size_t>(TokenKind::Strong)]=Yellow;
        code.Tokens[static_cast<size_t>(TokenKind::Code)]=gweni::Color(0x73, 0xda, 0xca);
        code.Tokens[static_cast<size_t>(TokenKind::Link)]=gweni::Color(0x2a, 0xc3, 0xde);
        code.Tokens[static_cast<size_t>(TokenKind::Template)]=gweni::Color(0xff, 0x00, 0x7c);
        code.Tokens[static_cast<size_t>(TokenKind::Added)]=Green;
        code.Tokens[static_cast<size_t>(TokenKind::Removed)]=Red;
        code.Tokens[static_cast<size_t>(TokenKind::Hunk)]=gweni::Color(0x0d, 0xb9, 0xd7);
        code.Tokens[static_cast<size_t>(TokenKind::Meta)]=gweni::Color(0xff, 0xc7, 0x77);
    }
    // a Timeline's tick labels as a Chart's, its captions primary
    Colors.Timeline.AxisText=FgDark;
    Colors.Timeline.CaptionText=Fg;
    Colors.Knob.ValueText=Fg;
    Colors.Knob.CaptionText=FgDark;
    // a CurveEditor's tick labels as a Chart's
    Colors.CurveEditor.TickText=FgDark;

    // a HexView: the bytes primary, the zero bytes and the non-printable dots
    // dimmed as imgui_memory_editor dims them, the addresses and the preview's
    // names a comment's, the ASCII and the values secondary
    Colors.HexView.Address=Muted;
    Colors.HexView.Byte=Fg;
    Colors.HexView.ZeroByte=Muted;
    Colors.HexView.Ascii=FgDark;
    Colors.HexView.NonPrintable=Muted;
    Colors.HexView.PreviewName=Muted;
    Colors.HexView.Preview=Fg;
    // a Terminal: Tokyo Night's terminal palette (its kitty and Windows
    // Terminal themes), on the editor background
    Colors.Terminal.Foreground=Fg;
    Colors.Terminal.Background=Bg;
    Colors.Terminal.Cursor=Fg;
    Colors.Terminal.CursorText=Bg;
    Colors.Terminal.Selection=gweni::Color(0x28, 0x34, 0x57);
    {
        static const gweni::Color ansi[16]={
            gweni::Color(0x15, 0x16, 0x1e), Red, Green, Yellow, Blue, Magenta, Cyan, FgDark,
            Line, gweni::Color(0xff, 0x89, 0x9d), gweni::Color(0x9f, 0xe0, 0x44), gweni::Color(0xfa, 0xba, 0x4a),
            gweni::Color(0x8d, 0xb0, 0xff), gweni::Color(0xc7, 0xa9, 0xff), gweni::Color(0xa4, 0xda, 0xff), Fg};

        for(size_t i=0; i < 16; ++i)
            Colors.Terminal.Ansi[i]=ansi[i];
    }
    // the hover is the background alone, so hovering writes no glyph slot
    Colors.Selectable.Normal=Fg;
    Colors.Selectable.Hover=Fg;
    Colors.Selectable.Selected=White;
    Colors.Selectable.Disabled=Muted;
    Colors.NavigationItem.Normal=Fg;
    Colors.NavigationItem.Selected=Cyan;
    Colors.NavigationItem.Disabled=Muted;
    // a segment's as a Selectable's, its check the accent
    Colors.SegmentedButton.Normal=Fg;
    Colors.SegmentedButton.Hover=Fg;
    Colors.SegmentedButton.Selected=White;
    Colors.SegmentedButton.Disabled=Muted;
    Colors.SegmentedButton.Check=Blue;
    // a step's title brighter while current, red in error
    Colors.Stepper.Title=FgDark;
    Colors.Stepper.TitleCurrent=Fg;
    Colors.Stepper.TitleDisabled=Muted;
    Colors.Stepper.Subtitle=Muted;
    Colors.Stepper.Error=Red;
    Colors.Stepper.Number=Fg;
    // a panel header's title as a label's, its description and chevron secondary
    Colors.CollapsiblePanel.Title=Fg;
    Colors.CollapsiblePanel.TitleDisabled=Muted;
    Colors.CollapsiblePanel.Description=FgDark;
    Colors.CollapsiblePanel.Chevron=FgDark;
    Colors.CollapsiblePanel.ChevronDisabled=Muted;
    // a calendar's days as a list's text, the other months' muted, a disabled
    // date dimmer still (the strong border's colour), the weekday row
    // secondary, today in the accent
    Colors.Calendar.Day=Fg;
    Colors.Calendar.OtherMonth=Muted;
    Colors.Calendar.Disabled=Line;
    Colors.Calendar.Selected=White;
    Colors.Calendar.Today=Blue;
    Colors.Calendar.Weekday=FgDark;
    Colors.Calendar.Title=Fg;

    // Tokyo Night's sizes, set with its colours so a theme's "metrics" applies
    // over them.
    Metrics.ScrollBarThickness=12;
}


//void drawButton(gweni::controls::Base *control, State state, bool depressed, bool hovered, bool disabled) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Input.Button.Normal.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(disabled)
//            return Textures.Input.Button.Disabled.draw(getRenderer(), control, control->getRenderBounds());
//
//        if(depressed)
//            return Textures.Input.Button.Pressed.draw(getRenderer(), control, control->getRenderBounds());
//
//        if(hovered)
//            return Textures.Input.Button.Hovered.draw(getRenderer(), control, control->getRenderBounds());
//
//        Textures.Input.Button.Normal.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Input.Button.Normal.remove(getRenderer(), control);
//    }
//}
//
//void drawMenuItem(gweni::controls::Base *control, State state, bool submenuOpen, bool checked) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Menu.Check.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        const gweni::Rect &rect=control->getRenderBounds();
//
//        if(submenuOpen || control->isHovered())
//            Textures.Menu.Hover.draw(getRenderer(), control, rect);
//
//        if(checked)
//            Textures.Menu.Check.draw(getRenderer(), control, gweni::Rect(rect.x + 4, rect.y + 3, 15, 15));
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Menu.Check.remove(getRenderer(), control);
//    }
//}
//
//void drawMenuStrip(gweni::controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Menu.Strip.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        Textures.Menu.Strip.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Menu.Strip.remove(getRenderer(), control);
//    }
//}
//
//void drawMenu(gweni::controls::Base *control, State state, bool paddingDisabled) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Menu.Strip.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(!paddingDisabled)
//        {
//            return Textures.Menu.BackgroundWithMargin.draw(getRenderer(), control, control->getRenderBounds());
//        }
//
//        Textures.Menu.Background.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Menu.Strip.remove(getRenderer(), control);
//    }
//}
//
//void drawMenuRightArrow(controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Menu.RightArrow.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        Textures.Menu.RightArrow.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Menu.RightArrow.remove(getRenderer(), control);
//    }
//}
//
//void drawShadow(gweni::controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Shadow.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        const gweni::Rect r=control->getRenderBounds() + Rect(-4, -4, 10, 10);
//        Textures.Shadow.draw(getRenderer(), control, r);
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Shadow.remove(getRenderer(), control);
//    }
//}
//
//void drawRadioButton(gweni::controls::Base *control, State state, bool selected, bool depressed) override
//{
//    if(state == State::Generate)
//    {
//        Textures.RadioButton.Active.Normal.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(selected)
//        {
//            if(control->isDisabled())
//                Textures.RadioButton.Disabled.Checked.draw(getRenderer(), control, control->getRenderBounds());
//            else
//                Textures.RadioButton.Active.Checked.draw(getRenderer(), control, control->getRenderBounds());
//        }
//        else
//        {
//            if(control->isDisabled())
//                Textures.RadioButton.Disabled.Normal.draw(getRenderer(), control, control->getRenderBounds());
//            else
//                Textures.RadioButton.Active.Normal.draw(getRenderer(), control, control->getRenderBounds());
//        }
//    }
//    else if(state == State::Remove)
//    {
//        Textures.RadioButton.Active.Normal.remove(getRenderer(), control);
//    }
//}
//
//void drawCheckBox(gweni::controls::Base *control, State state, bool selected, bool depressed) override
//{
//    if(state == State::Generate)
//    {
//        Textures.CheckBox.Active.Normal.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(selected)
//        {
//            if(control->isDisabled())
//                Textures.CheckBox.Disabled.Checked.draw(getRenderer(), control, control->getRenderBounds());
//            else
//                Textures.CheckBox.Active.Checked.draw(getRenderer(), control, control->getRenderBounds());
//        }
//        else
//        {
//            if(control->isDisabled())
//                Textures.CheckBox.Disabled.Normal.draw(getRenderer(), control, control->getRenderBounds());
//            else
//                Textures.CheckBox.Active.Normal.draw(getRenderer(), control, control->getRenderBounds());
//        }
//    }
//    else if(state == State::Remove)
//    {
//        Textures.CheckBox.Active.Normal.remove(getRenderer(), control);
//    }
//}
//
//void drawGroupBox(gweni::controls::Base *control, State state, int textStart, int textHeight, int textWidth) override
//{
//    if(state == State::Generate)
//    {
//        Textures.GroupBox.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        gweni::Rect rect=control->getRenderBounds();
//        rect.y+=textHeight/2;
//        rect.h-=textHeight/2;
//        Textures.GroupBox.draw(getRenderer(), control, rect, gweni::colors::White, ~(1<<1));
//        rect.x+=textStart + textWidth - 4;
//        rect.w-=textStart + textWidth - 4;
//        Textures.GroupBox.draw(getRenderer(), control, rect, gweni::colors::White, (1<<1));
//    }
//    else if(state == State::Remove)
//    {
//        Textures.GroupBox.remove(getRenderer(), control);
//    }
//}
//
//void drawTextBox(gweni::controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//        Textures.TextBox.Normal.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(control->isDisabled())
//            return Textures.TextBox.Disabled.draw(getRenderer(), control, control->getRenderBounds());
//
//        if(control->isFocussed())
//            Textures.TextBox.Focus.draw(getRenderer(), control, control->getRenderBounds());
//        else
//            Textures.TextBox.Normal.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.TextBox.Normal.remove(getRenderer(), control);
//    }
//}
//
//virtual void drawActiveTabButton(gweni::controls::Base *control, State state, DockPosition dir)
//{
//    if(state == State::Generate)
//    {
//        Textures.Tab.Right.Active.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(dir == DockPosition::Bottom)
//            Textures.Tab.Bottom.Active.draw(getRenderer(), control, control->getRenderBounds() + Rect(0, -8, 0, 8));
//        else if(dir == DockPosition::Top)
//            Textures.Tab.Top.Active.draw(getRenderer(), control, control->getRenderBounds() + Rect(0, 0, 0, 8));
//        else if(dir == DockPosition::Left)
//            Textures.Tab.Left.Active.draw(getRenderer(), control, control->getRenderBounds() + Rect(0, 0, 8, 0));
//        else if(dir == DockPosition::Right)
//            Textures.Tab.Right.Active.draw(getRenderer(), control, control->getRenderBounds() + Rect(-8, 0, 8, 0));
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Tab.Right.Active.remove(getRenderer(), control);
//    }
//}
//
//void drawTabButton(gweni::controls::Base *control, State state, bool active, DockPosition dir) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Tab.Right.Inactive.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(active)
//        {
//            drawActiveTabButton(control, state, dir);
//            return;
//        }
//
//        if(dir == DockPosition::Bottom)
//            Textures.Tab.Bottom.Inactive.draw(getRenderer(), control, control->getRenderBounds());
//        else if(dir == DockPosition::Top)
//            Textures.Tab.Top.Inactive.draw(getRenderer(), control, control->getRenderBounds());
//        else if(dir == DockPosition::Left)
//            Textures.Tab.Left.Inactive.draw(getRenderer(), control, control->getRenderBounds());
//        else if(dir == DockPosition::Right)
//            Textures.Tab.Right.Inactive.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Tab.Right.Inactive.remove(getRenderer(), control);
//    }
//}
//
//void drawTabControl(gweni::controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Tab.Control.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        Textures.Tab.Control.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Tab.Control.remove(getRenderer(), control);
//    }
//}
//
//void drawGenericPanel(controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Panel.Normal.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        Textures.Panel.Normal.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Panel.Normal.remove(getRenderer(), control);
//    }
//}
//
//void drawWindow(gweni::controls::Base *control, State state, int topHeight, bool inFocus) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Window.Normal.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(inFocus)
//            Textures.Window.Normal.draw(getRenderer(), control, control->getRenderBounds());
//        else
//            Textures.Window.Inactive.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Window.Normal.remove(getRenderer(), control);
//    }
//}
//
//void drawHighlight(gweni::controls::Base *control, State state) override
//{
//    PrimitiveIds &primitiveIds=control->getPrimitiveIds();
//    if(primitiveIds.size() < 1)
//        enlargePrimitiveIds(control, primitiveIds, 1);
//
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        gweni::Rect rect=control->getRenderBounds();
//        getRenderer()->setDrawColor(gweni::Color(255, 100, 255, 255));
//        getRenderer()->drawFilledRect(primitiveIds[0], rect);
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawScrollBar(gweni::controls::Base *control, State state, bool isHorizontal, bool depressed) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Scroller.TrackH.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(isHorizontal)
//            Textures.Scroller.TrackH.draw(getRenderer(), control, control->getRenderBounds());
//        else
//            Textures.Scroller.TrackV.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Scroller.TrackH.remove(getRenderer(), control);
//    }
//}
//
//void drawScrollBarBar(controls::Base *control, State state, bool depressed, bool isHovered, bool isHorizontal) override
//{
//    if(state == State::Generate)
//    {
//        return Textures.Scroller.ButtonV_Normal.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(!isHorizontal)
//        {
//            if(control->isDisabled())
//                return Textures.Scroller.ButtonV_Disabled.draw(getRenderer(), control, control->getRenderBounds());
//
//            if(depressed)
//                return Textures.Scroller.ButtonV_Down.draw(getRenderer(), control, control->getRenderBounds());
//
//            if(isHovered)
//                return Textures.Scroller.ButtonV_Hover.draw(getRenderer(), control, control->getRenderBounds());
//
//            return Textures.Scroller.ButtonV_Normal.draw(getRenderer(), control, control->getRenderBounds());
//        }
//
//        if(control->isDisabled())
//            return Textures.Scroller.ButtonH_Disabled.draw(getRenderer(), control, control->getRenderBounds());
//
//        if(depressed)
//            return Textures.Scroller.ButtonH_Down.draw(getRenderer(), control, control->getRenderBounds());
//
//        if(isHovered)
//            return Textures.Scroller.ButtonH_Hover.draw(getRenderer(), control, control->getRenderBounds());
//
//        return Textures.Scroller.ButtonH_Normal.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        return Textures.Scroller.ButtonV_Normal.remove(getRenderer(), control);
//    }
//}
//
//void drawProgressBar(gweni::controls::Base *control, State state, bool isHorizontal, float progress) override
//{
//    if(state == State::Generate)
//    {
//        Textures.ProgressBar.Front.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        gweni::Rect rect=control->getRenderBounds();
//        const gweni::Color FillColor(0, 211, 40, 255);
//
//        if(isHorizontal)
//        {
//            Textures.ProgressBar.Back.draw(getRenderer(), control, rect);
//            rect.w*=progress;
//
//            if(rect.w > 0)
//                Textures.ProgressBar.Front.draw(getRenderer(), control, rect);
//        }
//        else
//        {
//            Textures.ProgressBar.Back.draw(getRenderer(), control, rect);
//            const int inv_progress=rect.h * (1.f - progress);
//            rect.y+=inv_progress;
//            rect.h-=inv_progress;
//            Textures.ProgressBar.Front.draw(getRenderer(), control, rect);
//        }
//    }
//    else if(state == State::Remove)
//    {
//        Textures.ProgressBar.Front.remove(getRenderer(), control);
//    }
//}
//
//void drawListBox(gweni::controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Input.ListBox.Background.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        return Textures.Input.ListBox.Background.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Input.ListBox.Background.remove(getRenderer(), control);
//    }
//}
//
//void drawListBoxLine(gweni::controls::Base *control, State state, bool selected, bool even) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Input.ListBox.EvenLine.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(selected)
//        {
//            if(even)
//                return Textures.Input.ListBox.EvenLineSelected.draw(getRenderer(), control, control->getRenderBounds());
//            else
//                return Textures.Input.ListBox.OddLineSelected.draw(getRenderer(), control, control->getRenderBounds());
//        }
//
//        if(control->isHovered())
//            return Textures.Input.ListBox.Hovered.draw(getRenderer(), control, control->getRenderBounds());
//
//        if(even)
//            return Textures.Input.ListBox.EvenLine.draw(getRenderer(), control, control->getRenderBounds());
//
//        return Textures.Input.ListBox.OddLine.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Input.ListBox.EvenLine.remove(getRenderer(), control);
//    }
//}
//
//virtual void drawSliderNotchesH(gweni::controls::Base *control, State state, gweni::Rect rect, int numNotches, int dist)
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        if(numNotches == 0)
//            return;
//
//        PrimitiveIds &primitiveIds=control->getPrimitiveIds();
//
//        const float spacing=static_cast<float>(rect.w) / numNotches;
//
//        for(int i=0; i < numNotches + 1; ++i)
//        {
//            getRenderer()->drawFilledRect(primitiveIds[i], gweni::Rect(rect.x + spacing * i, rect.y + dist - 2, 1, 5));
//        }
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//virtual void drawSliderNotchesV(gweni::controls::Base *control, State state, gweni::Rect rect, int numNotches, int dist)
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        if(numNotches == 0)
//            return;
//
//        PrimitiveIds &primitiveIds=control->getPrimitiveIds();
//
//        const float spacing=static_cast<float>(rect.h) / numNotches;
//
//        for(int i=0; i < numNotches + 1; ++i)
//        {
//            getRenderer()->drawFilledRect(primitiveIds[i], gweni::Rect(rect.x + dist - 1, rect.y + spacing * i, 5, 1));
//        }
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawSlider(gweni::controls::Base *control, State state, bool isHorizontal, int numNotches, int barSize) override
//{
//    PrimitiveIds &primitiveIds=control->getPrimitiveIds();
//    if(primitiveIds.size() < numNotches+1)
//        enlargePrimitiveIds(control, primitiveIds, numNotches+1);
//
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        if(isHorizontal)
//        {
//            gweni::Rect rect=control->getRenderBounds();
//            rect.x+=barSize/2;
//            rect.w-=barSize;
//            rect.y+=rect.h/2 - 1;
//            rect.h=1;
//            getRenderer()->setDrawColor(gweni::Color(0, 0, 0, 100));
//            drawSliderNotchesH(control, state, rect, numNotches, barSize/2);
//            return getRenderer()->drawFilledRect(primitiveIds[numNotches], rect);
//        }
//
//        gweni::Rect rect=control->getRenderBounds();
//        rect.y+=barSize/2;
//        rect.h-=barSize;
//        rect.x+=rect.w/2 - 1;
//        rect.w=1;
//        getRenderer()->setDrawColor(gweni::Color(0, 0, 0, 100));
//        drawSliderNotchesV(control, state, rect, numNotches, barSize * 0.4);
//        return getRenderer()->drawFilledRect(primitiveIds[numNotches], rect);
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawComboBox(gweni::controls::Base *control, State state, bool down, bool menuOpen) override
//{
//    if(state == State::Generate)
//    {
//        Textures.Input.ComboBox.Normal.generate(getRenderer(), control);
//    }
//    else if(state == State::Update)
//    {
//        if(control->isDisabled())
//            return Textures.Input.ComboBox.Disabled.draw(getRenderer(), control, control->getRenderBounds());
//
//        if(down || menuOpen)
//            return Textures.Input.ComboBox.Down.draw(getRenderer(), control, control->getRenderBounds());
//
//        if(control->isHovered())
//            return Textures.Input.ComboBox.Hover.draw(getRenderer(), control, control->getRenderBounds());
//
//        Textures.Input.ComboBox.Normal.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//        Textures.Input.ComboBox.Normal.remove(getRenderer(), control);
//    }
//}
//
//void drawKeyboardHighlight(gweni::controls::Base *control, State state, const gweni::Rect &r, int offset) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        gweni::Rect rect=r;
//        rect.x+=offset;
//        rect.y+=offset;
//        rect.w-=offset * 2;
//        rect.h-=offset * 2;
//        //draw the top and bottom
//        bool skip=true;
//
//        size_t primitves=rect.w+rect.h;
//        PrimitiveIds &primitiveIds=control->getPrimitiveIds();
//        if(primitiveIds.size() < primitves)
//            enlargePrimitiveIds(control, primitiveIds, primitves);
//
//        size_t index=0;
//        for(int i=0; i < rect.w/2; i++)
//        {
//            m_render->setDrawColor(gweni::Color(0, 0, 0, 255));
//
//            if(!skip)
//            {
//                getRenderer()->drawPixel(&primitiveIds[index++], rect.x + (i * 2), rect.y);
//                getRenderer()->drawPixel(&primitiveIds[index++], rect.x + (i * 2), rect.y + rect.h - 1);
//            }
//            else
//            {
//                skip=!skip;
//            }
//        }
//
//        skip=false;
//
//        for(int i=0; i < rect.h/2; i++)
//        {
//            getRenderer()->setDrawColor(gweni::Color(0, 0, 0, 255));
//
//            if(!skip)
//            {
//                getRenderer()->drawPixel(&primitiveIds[index++], rect.x, rect.y + i * 2);
//                getRenderer()->drawPixel(&primitiveIds[index++], rect.x + rect.w - 1, rect.y + i * 2);
//            }
//            else
//            {
//                skip=!skip;
//            }
//        }
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawTooltip(gweni::controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        return Textures.Tooltip.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawScrollButton(gweni::controls::Base *control, State state, DockPosition direction,
//    bool depressed, bool hovered, bool disabled) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        int i=0;
//
//        if(direction == DockPosition::Top) { i=1; }
//        else if(direction == DockPosition::Right) { i=2; }
//        else if(direction == DockPosition::Bottom) { i=3; }
//
//        if(disabled)
//            return Textures.Scroller.Button.Disabled[i].draw(getRenderer(), control, control->getRenderBounds());
//
//        if(depressed)
//            return Textures.Scroller.Button.Down[i].draw(getRenderer(), control, control->getRenderBounds());
//
//        if(hovered)
//            return Textures.Scroller.Button.Hover[i].draw(getRenderer(), control, control->getRenderBounds());
//
//        return Textures.Scroller.Button.Normal[i].draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawComboDownArrow(gweni::controls::Base *control, State state, bool hovered, bool down,
//    bool menuOpen, bool disabled) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        if(disabled)
//            return Textures.Input.ComboBox.Button.Disabled.draw(getRenderer(), control, control->getRenderBounds());
//
//        if(down || menuOpen)
//            return Textures.Input.ComboBox.Button.Down.draw(getRenderer(), control, control->getRenderBounds());
//
//        if(hovered)
//            return Textures.Input.ComboBox.Button.Hover.draw(getRenderer(), control, control->getRenderBounds());
//
//        Textures.Input.ComboBox.Button.Normal.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawNumericUpDownButton(gweni::controls::Base *control, State state, bool depressed, bool bUp) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        if(bUp)
//        {
//            if(control->isDisabled())
//                return Textures.Input.UpDown.Up.Disabled.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//            if(depressed)
//                return Textures.Input.UpDown.Up.Down.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//            if(control->isHovered())
//                return Textures.Input.UpDown.Up.Hover.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//            return Textures.Input.UpDown.Up.Normal.drawCenter(getRenderer(), control, control->getRenderBounds());
//        }
//
//        if(control->isDisabled())
//            return Textures.Input.UpDown.Down.Disabled.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//        if(depressed)
//            return Textures.Input.UpDown.Down.Down.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//        if(control->isHovered())
//            return Textures.Input.UpDown.Down.Hover.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//        return Textures.Input.UpDown.Down.Normal.drawCenter(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawStatusBar(controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        Textures.StatusBar.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawTreeButton(controls::Base *control, State state, bool open) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        const gweni::Rect &rect=control->getRenderBounds();
//
//        if(open)
//            Textures.Tree.Minus.draw(getRenderer(), control, rect);
//        else
//            Textures.Tree.Plus.draw(getRenderer(), control, rect);
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawMenuDivider(controls::Base *control, State state) override
//{
//    PrimitiveIds &primitiveIds=control->getPrimitiveIds();
//    if(primitiveIds.size() < 1)
//        enlargePrimitiveIds(control, primitiveIds, 1);
//
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        const gweni::Rect &rect=control->getRenderBounds();
//        getRenderer()->setDrawColor(gweni::Color(0, 0, 0, 100));
//        getRenderer()->drawFilledRect(primitiveIds[0], rect);
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawTreeControl(controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        Textures.Tree.Background.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawSlideButton(gweni::controls::Base *control, State state, bool depressed, bool horizontal) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        if(!horizontal)
//        {
//            if(control->isDisabled())
//                return Textures.Input.Slider.V.Disabled.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//            if(depressed)
//                return Textures.Input.Slider.V.Down.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//            if(control->isHovered())
//                return Textures.Input.Slider.V.Hover.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//            return Textures.Input.Slider.V.Normal.drawCenter(getRenderer(), control, control->getRenderBounds());
//        }
//
//        if(control->isDisabled())
//            return Textures.Input.Slider.H.Disabled.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//        if(depressed)
//            return Textures.Input.Slider.H.Down.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//        if(control->isHovered())
//            return Textures.Input.Slider.H.Hover.drawCenter(getRenderer(), control, control->getRenderBounds());
//
//        Textures.Input.Slider.H.Normal.drawCenter(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawTreeNode(controls::Base *control, State state, bool open, bool selected,
//    int labelHeight, int labelWidth, int halfWay,
//    int lastBranch, bool isRoot) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        if(selected)
//        {
//            Textures.Selection.draw(getRenderer(), control, gweni::Rect(17, 0, labelWidth+2, labelHeight-1));
//        }
//    }
//    else if(state == State::Remove)
//    {
//    }
//
////        Base::drawTreeNode(ctrl, open, selected, labelHeight, labelWidth,
////            halfWay, lastBranch, isRoot);
//}
//
//void drawCategoryHolder(controls::Base *control, State state) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        Textures.CategoryList.Outer.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//    }
//}
//
//void drawCategoryInner(controls::Base *control, State state, bool collapsed) override
//{
//    if(state == State::Generate)
//    {
//    }
//    else if(state == State::Update)
//    {
//        if(collapsed)
//            return Textures.CategoryList.Header.draw(getRenderer(), control, control->getRenderBounds());
//
//        Textures.CategoryList.Inner.draw(getRenderer(), control, control->getRenderBounds());
//    }
//    else if(state == State::Remove)
//    {
//    }
//}


}//namespace textured
}//namespace skin
}//namespace gweni
