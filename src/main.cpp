#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <random>
using namespace geode::prelude;

namespace {
struct Obj { int id; float x, y, rot; };
struct Theme { char const* name; ccColor3B bg, ground, solid, glow, depth, air, pulse; bool blend; };
Theme const THEMES[] = {
    {"TS2 (B&W)", {0,0,0}, {10,10,10}, {255,255,255}, {170,170,170}, {70,70,70}, {220,220,220}, {90,90,90}, true},
    {"Slaughterhouse", {22,2,4}, {50,0,5}, {255,42,53}, {200,10,20}, {90,6,14}, {140,0,10}, {255,160,40}, true},
    {"White Hell", {244,244,244}, {220,220,220}, {10,10,10}, {150,150,150}, {130,130,130}, {20,20,20}, {90,90,90}, false},
};
// max spikes in a row, gap in blocks, speed portal, speed factor, ship gap in blocks
struct Diff { char const* name; int spikes; float gap; int portal; float speed, ship; };
Diff const DIFFS[] = {
    {"Easy",1,9,201,1,6}, {"Normal",2,8,201,1,5.5f}, {"Hard",2,7,201,1,5}, {"Harder",2,7,202,1.24f,5},
    {"Insane",3,7,202,1.24f,4.5f}, {"Easy Demon",3,6,202,1.24f,4}, {"Medium Demon",3,6,202,1.24f,3.75f},
    {"Hard Demon",3,5.5f,203,1.5f,3.75f}, {"Insane Demon",3,5,203,1.5f,3.5f}, {"Extreme Demon",3,5,203,1.5f,3},
};
std::mt19937 rng{std::random_device{}()};
int rnd(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); }

// channels: 1 gameplay, 2 glow, 3 3D depth, 4 air deco
void add(std::string& s, int id, float x, float y, float rot = 0, std::string const& extra = "") {
    s += fmt::format("1,{},2,{},3,{},6,{}{};", id, x, y, rot, extra);
}
std::string deco(int ch, int layer, float sx = 1, float sy = 1) {
    return fmt::format(",21,{0},22,{0},24,{1},128,{2},129,{3},121,1", ch, layer, sx, sy);
}

std::vector<Obj> makeLayout(Diff const& d) {
    std::vector<Obj> out;
    out.push_back({d.portal, 45, 45, 0});
    float x = 360;
    auto cubePart = [&](int count) {
        for (int i = 0; i < count; ++i) {
            if (rnd(0, 4) == 0) { // one-block platform
                for (int k = 0; k < 4; ++k) out.push_back({1, x + k * 30, 15, 0});
                x += 120;
            } else {
                int n = rnd(1, d.spikes);
                for (int k = 0; k < n; ++k) out.push_back({8, x + k * 30, 15, 0});
                x += n * 30;
            }
            x += (d.gap + rnd(0, 2)) * 30 * d.speed;
        }
    };
    auto shipPart = [&](int columns) {
        out.push_back({13, x, 45, 0});
        x += 240 * d.speed;
        float c = 150, half = d.ship * 15;
        for (int i = 0; i < columns; ++i, x += 30) {
            if (i && i % 6 == 0) c = std::clamp(c + rnd(-1, 1) * 30.f, half + 30, 270 - half);
            // columns are filled down to the ground and up to the ship ceiling
            for (float y = c - half - 15; y > -15; y -= 30) out.push_back({1, x, y, 0});
            for (float y = c + half + 15; y < 315; y += 30) out.push_back({1, x, y, 0});
        }
        out.push_back({12, x, c - 45, 0});
        out.push_back({12, x, c + 45, 0});
        x += 420 * d.speed;
    };
    cubePart(12); shipPart(48); cubePart(12); shipPart(48); cubePart(10);
    return out;
}

std::string decorate(std::vector<Obj> const& base, Theme const& t) {
    std::string s;
    auto color = [&](int ch, ccColor3B c, bool blend) {
        add(s, 899, 15, 600 + (ch % 10) * 30, 0, fmt::format(",7,{},8,{},9,{},10,0,23,{},35,1,17,{}",
            (int)c.r, (int)c.g, (int)c.b, ch, blend ? 1 : 0));
    };
    color(1000, t.bg, false); color(1001, t.ground, false);
    color(1, t.solid, false); color(2, t.glow, t.blend); color(3, t.depth, false); color(4, t.air, false);

    float end = 600;
    for (auto const& o : base) {
        end = std::max(end, o.x);
        add(s, o.id, o.x + 8, o.y + 8, o.rot, deco(3, -1));               // 3D depth
        if (rnd(0, 2) == 0) add(s, o.id, o.x, o.y, o.rot, deco(2, -3, 1.35f, 1.35f)); // glow halo
    }
    int const saws[] = {88, 89, 98};
    for (float x = 150; x < end; x += 120) { // air decoration
        add(s, saws[rnd(0, 2)], x + rnd(-40, 40), rnd(360, 450), 0, deco(4, -3, .7f, .7f));
        for (int i = 0; i < 4; ++i)
            add(s, 1, x + rnd(-60, 60), rnd(320, 480), 45, deco(i % 2 ? 2 : 4, -3, .25f, .25f));
    }
    for (float x = 300; x < end; x += 330) { // lightning
        float lx = x, ly = 480;
        for (int i = 0; i < 6; ++i, ly -= 32) {
            float step = (i % 2 ? 1 : -1) * rnd(8, 18);
            add(s, 8, lx + step / 2, ly, step > 0 ? 150 : 210, deco(2, -3, .15f, 1.4f));
            lx += step;
        }
    }
    for (float x = 300; x < end; x += 150) { // pulsing
        add(s, 1006, x, 690, 0, fmt::format(",7,{},8,{},9,{},45,0.05,46,0.05,47,0.3,51,2,52,0",
            (int)t.pulse.r, (int)t.pulse.g, (int)t.pulse.b));
    }
    return s;
}
}

class AutoDecoPopup : public geode::Popup {
    LevelEditorLayer* m_lel = nullptr;
    int m_theme = 0, m_diff = 0, m_demon = 0;
    CCMenu* m_menu = nullptr;

    void button(std::string const& text, float y, geode::Function<void()> fn) {
        auto spr = ButtonSprite::create(text.c_str());
        spr->setScale(.7f);
        auto item = CCMenuItemExt::createSpriteExtra(spr, [fn = std::move(fn)](auto) mutable { fn(); });
        item->setPosition({150, y});
        m_menu->addChild(item);
    }
    void later() {
        Loader::get()->queueInMainThread([self = Ref(this)] { self->refresh(); });
    }
    void refresh() {
        m_menu->removeAllChildren();
        button(fmt::format("Theme: {}", THEMES[m_theme].name), 190, [this] { m_theme = (m_theme + 1) % 3; later(); });
        button(fmt::format("Difficulty: {}", m_diff < 5 ? DIFFS[m_diff].name : "Demon"), 152,
            [this] { m_diff = (m_diff + 1) % 6; later(); });
        if (m_diff == 5)
            button(DIFFS[5 + m_demon].name, 114, [this] { m_demon = (m_demon + 1) % 5; later(); });
        button("Generate + Deco", 68, [this] { generate(); });
        button("Deco My Layout", 30, [this] { decorateExisting(); });
    }
    void place(std::string const& s) {
        m_lel->createObjectsFromString(s, false, false);
    }
    void generate() {
        if (m_lel->m_objects->count() > 0)
            return FLAlertLayer::create("AutoDeco", "Open an <cy>empty level</c> to generate a layout.", "OK")->show();
        auto layout = makeLayout(DIFFS[m_diff < 5 ? m_diff : 5 + m_demon]);
        std::string s;
        for (auto const& o : layout) add(s, o.id, o.x, o.y, o.rot, ",21,1,22,1");
        place(s + decorate(layout, THEMES[m_theme]));
        this->onClose(nullptr);
    }
    void decorateExisting() {
        std::vector<Obj> base;
        for (auto obj : CCArrayExt<GameObject*>(m_lel->m_objects)) {
            if (obj->m_isNoTouch)
                return FLAlertLayer::create("AutoDeco", "This level already has decoration.", "OK")->show();
            if (obj->m_objectType == GameObjectType::Solid || obj->m_objectType == GameObjectType::Hazard)
                // the editor draws objects 90 units above their saved height
                base.push_back({obj->m_objectID, obj->getPositionX(), obj->getPositionY() - 90, obj->getRotation()});
        }
        if (base.empty())
            return FLAlertLayer::create("AutoDeco", "No blocks or spikes to decorate.", "OK")->show();
        place(decorate(base, THEMES[m_theme]));
        this->onClose(nullptr);
    }
    bool init(LevelEditorLayer* lel) {
        if (!Popup::init(300, 250)) return false;
        m_lel = lel;
        this->setTitle("AutoDeco Pro");
        m_menu = CCMenu::create();
        m_menu->setPosition({0, 0});
        m_mainLayer->addChild(m_menu);
        refresh();
        return true;
    }
public:
    static AutoDecoPopup* create(LevelEditorLayer* lel) {
        auto ret = new AutoDecoPopup;
        if (ret->init(lel)) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};

class $modify(AutoDecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* lel) {
        if (!EditorUI::init(lel)) return false;
        auto spr = ButtonSprite::create("Deco");
        spr->setScale(.6f);
        auto item = CCMenuItemExt::createSpriteExtra(spr, [lel](auto) { AutoDecoPopup::create(lel)->show(); });
        auto menu = CCMenu::create();
        auto size = CCDirector::get()->getWinSize();
        menu->setPosition({size.width / 2, size.height - 55});
        menu->addChild(item);
        menu->setID("autodeco-menu"_spr);
        this->addChild(menu, 100);
        return true;
    }
};
