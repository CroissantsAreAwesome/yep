#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/utils/web.hpp>
#include <algorithm>
#include <climits>
#include <cmath>
#include <tuple>
#include <set>
#include <sstream>

using namespace geode::prelude;

namespace ai {

static constexpr float GRID = 30.f;
static constexpr float GROUND_Y = 105.f; // center of the first row of blocks on the ground

inline std::vector<int> parseIds(std::string const& s) {
    std::vector<int> ids;
    std::stringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        auto n = numFromString<int>(tok);
        if (n.isOk() && n.unwrap() > 0) ids.push_back(n.unwrap());
    }
    return ids;
}

template <class T>
inline T setting(char const* key) { return Mod::get()->getSettingValue<T>(key); }

// IDs the AI is allowed to use by default (well-known gameplay objects).
inline std::set<int> basePalette() {
    return {
        1, 2, 3, 4, 5, 6, 7, 40,                // blocks, slab
        8, 39,                                  // spike, small spike
        35, 67, 140, 36, 84, 141,               // pads + orbs
        10, 11, 12, 13, 47, 111, 660, 745, 1331, // portals
        200, 201, 202, 203, 1334                // speed portals
    };
}

inline std::string paletteText() {
    return
        "Built-in object IDs you may use:\n"
        "- 1 = block (2-7 = other block skins), 40 = slab (half-height block)\n"
        "- 8 = spike, 39 = small spike\n"
        "- pads: 35 yellow, 67 blue, 140 pink. orbs: 36 yellow, 84 blue, 141 pink\n"
        "- portals: 12 cube, 13 ship, 47 ball, 111 ufo, 660 wave, 745 robot, 1331 spider, "
        "10 gravity-down, 11 gravity-up\n"
        "- speed portals: 200 = 0.5x, 201 = 1x, 202 = 2x, 203 = 3x, 1334 = 4x\n";
}

struct Placement { int id; int gx; int gy; float rot; float scale; };

inline std::string buildSystemPrompt(int width, int budget, int sec, int secCount) {
    std::string gameplay = setting<std::string>("gameplay");
    std::string diff = setting<std::string>("difficulty");
    std::string style = setting<std::string>("style");
    int decoPct = (int)setting<int64_t>("deco-percent");
    std::string extra = setting<std::string>("extra-instructions");
    std::string custom = setting<std::string>("custom-ids");
    std::string deco = setting<std::string>("deco-ids");
    std::string blocked = setting<std::string>("blocked-ids");

    std::stringstream s;
    s << "You are the level-building engine inside a Geometry Dash level editor mod. "
         "You output ONLY a JSON array, no prose, no markdown fences.\n\n"
         "FORMAT: [[id,x,y,rotation,scale],...]  (id=int, x/y=int grid cells, rotation=degrees, scale=float)\n"
         "COORDINATES: one grid cell = one block. x=0 is the left edge of this section and goes right "
         "up to x=" << (width - 1) << ". y=0 is the row of blocks resting directly on the ground; y goes up. "
         "Keep y between 0 and 30 (up to 8 for most things unless the idea needs height).\n\n"
         << paletteText();
    if (!deco.empty())
        s << "Non-solid DECORATION IDs (use these for decoration, they have no hitbox): " << deco << "\n";
    if (!custom.empty())
        s << "Extra IDs you may also use: " << custom << "\n";
    if (!blocked.empty())
        s << "NEVER use these IDs: " << blocked << "\n";

    s << "\nSECTION: this is section " << (sec + 1) << " of " << secCount << ". "
         "Use about " << budget << " objects (at most " << budget << "). "
         "Keep the first 3 columns and last 3 columns of the section flat and safe "
         "(no hazards, nothing but ground-level blocks/deco) so sections join seamlessly. ";
    if (sec == 0) s << "This section starts the level. ";
    if (sec + 1 == secCount) s << "This section ends the level. ";
    s << "Return to cube mode and 1x speed before the end of the section unless this is the final section.\n\n";

    s << "CONTENT MODE: " << gameplay << ". ";
    if (gameplay == "decoration only")
        s << "Place NO spikes/pads/orbs/portals. Decorate the space with " <<
             (deco.empty() ? "blocks and slabs arranged as scenery" : "the deco IDs") << ".";
    else if (gameplay == "gameplay only")
        s << "Place only gameplay objects, no purely decorative objects.";
    else
        s << "About " << decoPct << "% of the objects should be decoration, the rest gameplay.";
    s << "\nDIFFICULTY: " << diff << ". VISUAL STYLE: " << style << ".\n\n"
         "RULES:\n"
         "- The level must be beatable in cube mode at 1x speed: a cube jump clears about 2 spikes in a row or a 2-3 cell gap, "
         "and about 2 cells of height without help. Leave breathing room.\n"
         "- Spikes must sit on top of a block or on the ground. No overlapping duplicates of the same id at the same cell.\n"
         "- Use symmetry, repetition and clear structure so it looks designed, not random.\n"
         "- Never output more than the object budget.\n";
    if (!extra.empty()) s << "\nUSER STANDING INSTRUCTIONS: " << extra << "\n";
    return s.str();
}

inline std::string buildDecoratePrompt(int width, int budget, int sec, int secCount) {
    std::string style = setting<std::string>("style");
    std::string extra = setting<std::string>("extra-instructions");
    std::string custom = setting<std::string>("custom-ids");
    std::string deco = setting<std::string>("deco-ids");
    std::string blocked = setting<std::string>("blocked-ids");

    std::stringstream s;
    s << "You are the decoration engine inside a Geometry Dash level editor mod. A player already built a "
         "gameplay layout. Your job is to DECORATE it: add purely decorative objects around, behind and between "
         "the existing objects so it looks like a polished, finished level. "
         "You output ONLY a JSON array, no prose, no markdown fences.\n\n"
         "INPUT: the existing layout as [[id,x,y,rotation],...] in grid cells (one cell = one block). "
         "x=0 is the left edge of YOUR window and your window is x=0.." << (width - 1) << "; the input also "
         "includes 4 columns of context on each side (x from -4 up to " << (width + 3) << "). "
         "y=0 is the row resting on the ground, y goes up. Existing objects must never be moved, removed or duplicated.\n"
         "OUTPUT: [[id,x,y,rotation,scale],...] with x in 0.." << (width - 1) << " ONLY, y between -2 and 45.\n\n"
         "ALLOWED OBJECT IDS (non-solid decoration only, you may use NOTHING else): "
      << (deco.empty() ? "" : deco) << (deco.empty() || custom.empty() ? "" : ",") << custom << "\n";
    if (!blocked.empty()) s << "NEVER use these IDs: " << blocked << "\n";

    s << "\nWINDOW: " << (sec + 1) << " of " << secCount << ". Use about " << budget
      << " objects (never more than " << budget << "). VISUAL STYLE: " << style << ".\n\n"
         "RULES:\n"
         "- Decoration must not hurt readability: never cover the cell of a spike, pad, orb or portal, "
         "and keep the player's path clearly visible.\n"
         "- Concentrate decoration along the edges and corners of blocks, on top of platforms, along the ground, "
         "and as background scenery behind structures.\n"
         "- Use symmetry, repetition and variety in scale and rotation so it looks designed, not random.\n"
         "- Keep the same look across windows (consistent style).\n";
    if (!extra.empty()) s << "\nUSER STANDING INSTRUCTIONS: " << extra << "\n";
    return s.str();
}

} // namespace ai

class AIPopup : public geode::Popup<> {
protected:
    TextInput* m_input = nullptr;
    Slider* m_slider = nullptr;
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_detailLabel = nullptr;
    CCMenuItemSpriteExtra* m_buildBtn = nullptr;
    EventListener<web::WebTask> m_listener;

    // build state
    bool m_running = false;
    bool m_decorate = false;
    struct LayoutObj { int id; int gx; int gy; int rot; };
    std::vector<LayoutObj> m_layout;
    int m_minGX = 0;
    int m_maxGX = 0;
    ButtonSprite* m_modeSpr = nullptr;
    CCLabelBMFont* m_detailTitle = nullptr;
    std::string m_idea;
    int m_sections = 1;
    int m_width = 40;
    int m_perSection = 100;
    int m_startGX = 0;
    int m_placedTotal = 0;
    Ref<CCArray> m_placedObjects;

    static int detailFromSlider(float v) { return 10 + (int)std::round(v * v * 1990.f); }
    static float sliderFromDetail(int d) { return std::sqrt(std::max(0.f, (d - 10) / 1990.f)); }

    bool setup() override {
        this->setTitle("AI Level Builder");

        auto size = m_mainLayer->getContentSize();

        m_input = TextInput::create(size.width - 40.f, "Describe your level or give ideas...", "chatFont.fnt");
        m_input->setMaxCharCount(800);
        m_input->setCommonFilter(CommonFilter::Any);
        m_mainLayer->addChildAtPosition(m_input, Anchor::Top, {0.f, -62.f});

        m_modeSpr = ButtonSprite::create("Mode: Build new level", 170, true, "bigFont.fnt", "GJ_button_04.png", 30.f, .5f);
        auto modeBtn = CCMenuItemSpriteExtra::create(m_modeSpr, this, menu_selector(AIPopup::onMode));
        m_buttonMenu->addChildAtPosition(modeBtn, Anchor::Center, {0.f, 36.f});

        m_detailTitle = CCLabelBMFont::create("Detail (objects)", "goldFont.fnt");
        m_detailTitle->setScale(0.5f);
        m_mainLayer->addChildAtPosition(m_detailTitle, Anchor::Center, {0.f, 8.f});

        int detail = (int)ai::setting<int64_t>("detail");
        m_slider = Slider::create(this, menu_selector(AIPopup::onDetail), 0.8f);
        m_slider->setValue(sliderFromDetail(detail));
        m_mainLayer->addChildAtPosition(m_slider, Anchor::Center, {0.f, -14.f});

        m_detailLabel = CCLabelBMFont::create(std::to_string(detail).c_str(), "bigFont.fnt");
        m_detailLabel->setScale(0.45f);
        m_mainLayer->addChildAtPosition(m_detailLabel, Anchor::Center, {0.f, -36.f});

        m_status = CCLabelBMFont::create("Ready.", "chatFont.fnt");
        m_status->setScale(0.7f);
        m_mainLayer->addChildAtPosition(m_status, Anchor::Bottom, {0.f, 55.f});

        auto buildSpr = ButtonSprite::create("Build!", 80, true, "goldFont.fnt", "GJ_button_01.png", 30.f, .8f);
        m_buildBtn = CCMenuItemSpriteExtra::create(buildSpr, this, menu_selector(AIPopup::onBuild));
        m_buttonMenu->addChildAtPosition(m_buildBtn, Anchor::Bottom, {50.f, 25.f});

        auto setSpr = ButtonSprite::create("Settings", 80, true, "bigFont.fnt", "GJ_button_04.png", 30.f, .6f);
        auto setBtn = CCMenuItemSpriteExtra::create(setSpr, this, menu_selector(AIPopup::onSettings));
        m_buttonMenu->addChildAtPosition(setBtn, Anchor::Bottom, {-50.f, 25.f});

        refreshMode();
        return true;
    }

    void onDetail(CCObject* sender) {
        float v = static_cast<SliderThumb*>(sender)->getValue();
        int d = detailFromSlider(v);
        Mod::get()->setSettingValue<int64_t>("detail", d);
        m_detailLabel->setString(std::to_string(d).c_str());
    }

    void onSettings(CCObject*) { openSettingsPopup(Mod::get(), false); }

    void setStatus(std::string const& s) { m_status->setString(s.c_str()); }

    void finish(std::string const& msg) {
        m_running = false;
        m_buildBtn->setEnabled(true);
        setStatus(msg);
    }

    void refreshMode() {
        m_decorate = ai::setting<std::string>("mode") == "decorate existing layout";
        m_modeSpr->setString(m_decorate ? "Mode: Decorate layout" : "Mode: Build new level");
        m_input->setPlaceholder(m_decorate ? "Style ideas for decorating (optional)..."
                                           : "Describe your level or give ideas...");
        m_detailTitle->setString(m_decorate ? "Detail (deco objects)" : "Detail (objects)");
    }

    void onMode(CCObject*) {
        if (m_running) return;
        bool wasDecorate = ai::setting<std::string>("mode") == "decorate existing layout";
        Mod::get()->setSettingValue<std::string>("mode", wasDecorate ? "build new level" : "decorate existing layout");
        refreshMode();
    }

    // Reads the objects of the level (or the selection) into m_layout.
    bool gatherLayout(LevelEditorLayer* lel) {
        m_layout.clear();
        bool useSelection = ai::setting<std::string>("decorate-scope") == "selected objects";
        CCArray* src = useSelection ? lel->m_editorUI->getSelectedObjects() : lel->m_objects;
        if (!src || src->count() == 0) return false;

        m_minGX = INT_MAX;
        m_maxGX = INT_MIN;
        for (auto obj : CCArrayExt<GameObject*>(src)) {
            if (!obj) continue;
            auto p = obj->getPosition();
            LayoutObj o;
            o.id = obj->m_objectID;
            o.gx = (int)std::floor(p.x / ai::GRID);
            o.gy = (int)std::round((p.y - ai::GROUND_Y) / ai::GRID);
            o.rot = (int)std::round(obj->getRotation());
            m_layout.push_back(o);
            m_minGX = std::min(m_minGX, o.gx);
            m_maxGX = std::max(m_maxGX, o.gx);
        }
        return !m_layout.empty();
    }

    int originFor(int sec) const {
        return (m_decorate ? m_minGX : m_startGX) + sec * m_width;
    }

    bool windowEmpty(int sec) const {
        int origin = originFor(sec);
        for (auto const& o : m_layout)
            if (o.gx >= origin && o.gx < origin + m_width) return false;
        return true;
    }

    std::string layoutForWindow(int sec) const {
        int origin = originFor(sec);
        std::stringstream ls;
        ls << "[";
        int count = 0;
        for (auto const& o : m_layout) {
            if (o.gx < origin - 4 || o.gx >= origin + m_width + 4) continue;
            if (count >= 1200) break; // keep the request a sane size
            if (count) ls << ",";
            ls << "[" << o.id << "," << (o.gx - origin) << "," << o.gy << "," << o.rot << "]";
            count++;
        }
        ls << "]";
        return ls.str();
    }

    void onBuild(CCObject*) {
        if (m_running) return;
        auto lel = LevelEditorLayer::get();
        if (!lel) { setStatus("Open the editor first."); return; }

        if (ai::setting<std::string>("api-key").empty()) {
            setStatus("Set your API key in Settings first.");
            return;
        }
        refreshMode();
        m_idea = m_input->getString();

        int detail = (int)ai::setting<int64_t>("detail");
        int chunk = (int)ai::setting<int64_t>("chunk-size");
        m_width = (int)ai::setting<int64_t>("section-width");
        m_placedTotal = 0;
        m_placedObjects = CCArray::create();

        if (m_decorate) {
            if (ai::parseIds(ai::setting<std::string>("deco-ids")).empty() &&
                ai::parseIds(ai::setting<std::string>("custom-ids")).empty()) {
                setStatus("Set Deco object IDs in Settings first.");
                return;
            }
            if (!gatherLayout(lel)) {
                setStatus(ai::setting<std::string>("decorate-scope") == "selected objects"
                    ? "Select some objects first." : "The level is empty.");
                return;
            }
            if (m_idea.empty())
                m_idea = "Decorate this layout tastefully so it looks like a polished finished level.";
            int span = m_maxGX - m_minGX + 1;
            m_sections = std::max(1, std::max((int)std::ceil((double)span / m_width),
                                              (int)std::ceil((double)detail / chunk)));
            m_width = std::max(8, (int)std::ceil((double)span / m_sections));
            m_sections = std::max(1, (int)std::ceil((double)span / m_width));
        } else {
            if (m_idea.empty()) m_idea = "Surprise me with a cool, well-designed level.";
            m_sections = std::max(1, (int)std::ceil((double)detail / chunk));
            if (ai::setting<std::string>("place-at") == "level start") {
                m_startGX = 0;
            } else {
                auto win = CCDirector::get()->getWinSize();
                auto p = lel->m_objectLayer->convertToNodeSpace({ win.width * 0.2f, win.height / 2.f });
                m_startGX = (int)std::floor(p.x / ai::GRID);
            }
        }
        m_perSection = std::max(10, detail / m_sections);

        m_running = true;
        m_buildBtn->setEnabled(false);
        runSection(0);
    }

    void completeBuild() {
        if (ai::setting<bool>("select-after") && m_placedObjects->count() > 0) {
            if (auto lel = LevelEditorLayer::get()) lel->m_editorUI->selectObjects(m_placedObjects, false);
        }
        finish(fmt::format("Done! Placed {} objects.", m_placedTotal));
    }

    void runSection(int sec) {
        if (m_decorate) {
            while (sec < m_sections && windowEmpty(sec)) sec++;
            if (sec >= m_sections) { completeBuild(); return; }
        }
        setStatus(fmt::format("Asking AI... section {}/{} (keep this open)", sec + 1, m_sections));

        std::string system, user;
        if (m_decorate) {
            system = ai::buildDecoratePrompt(m_width, m_perSection, sec, m_sections);
            user = fmt::format(
                "Decoration idea from the user:\n{}\n\nExisting layout for this window (x is relative to the window):\n{}\n\n"
                "Output only the JSON array of NEW decoration objects.",
                m_idea, layoutForWindow(sec));
        } else {
            system = ai::buildSystemPrompt(m_width, m_perSection, sec, m_sections);
            user = fmt::format(
                "Level idea from the user:\n{}\n\nBuild section {} of {} now. Output only the JSON array.",
                m_idea, sec + 1, m_sections);
        }

        std::string provider = ai::setting<std::string>("provider");
        std::string key = ai::setting<std::string>("api-key");
        std::string model = ai::setting<std::string>("model");
        std::string base = ai::setting<std::string>("base-url");
        int maxTokens = (int)ai::setting<int64_t>("max-tokens");
        double temp = ai::setting<double>("temperature");

        web::WebRequest req;
        req.timeout(std::chrono::seconds(180));
        req.header("Content-Type", "application/json");
        matjson::Value body;
        std::string url;
        bool anthropic = (provider == "anthropic");

        body["model"] = model;
        body["temperature"] = temp;
        if (anthropic) {
            url = base.empty() ? "https://api.anthropic.com/v1/messages" : base;
            req.header("x-api-key", key);
            req.header("anthropic-version", "2023-06-01");
            body["max_tokens"] = maxTokens;
            body["system"] = system;
            body["messages"] = std::vector<matjson::Value>{ matjson::makeObject({
                { "role", "user" }, { "content", user } }) };
        } else {
            if (base.empty()) url = "https://api.openai.com/v1/chat/completions";
            else {
                while (!base.empty() && base.back() == '/') base.pop_back();
                url = base.ends_with("/chat/completions") ? base : base + "/chat/completions";
            }
            req.header("Authorization", "Bearer " + key);
            body["max_tokens"] = maxTokens;
            body["messages"] = std::vector<matjson::Value>{
                matjson::makeObject({ { "role", "system" }, { "content", system } }),
                matjson::makeObject({ { "role", "user" }, { "content", user } }) };
        }
        req.bodyJSON(body);

        m_listener.bind([this, sec, anthropic](web::WebTask::Event* e) {
            if (e->isCancelled()) { finish("Request cancelled."); return; }
            auto res = e->getValue();
            if (!res) return;

            auto json = res->json();
            if (!res->ok()) {
                std::string msg = fmt::format("HTTP {}", res->code());
                if (json.isOk()) {
                    auto err = (*json)["error"]["message"].asString();
                    if (err.isOk()) msg += ": " + *err;
                }
                log::error("AI request failed: {}", msg);
                finish(msg.substr(0, 90));
                return;
            }
            if (!json.isOk()) { finish("AI sent something that isn't JSON."); return; }

            std::string text;
            if (anthropic) text = (*json)["content"][0]["text"].asString().unwrapOr("");
            else text = (*json)["choices"][0]["message"]["content"].asString().unwrapOr("");

            if (ai::setting<bool>("debug-log")) log::info("AI raw output (section {}): {}", sec + 1, text);

            m_placedTotal += placeFromText(text, sec);
            if (sec + 1 < m_sections) runSection(sec + 1);
            else completeBuild();
        });
        m_listener.setFilter(req.post(url));
    }

    int placeFromText(std::string const& text, int sec) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return 0;

        auto a = text.find('[');
        auto b = text.rfind(']');
        if (a == std::string::npos || b == std::string::npos || b <= a) {
            log::warn("AI output had no JSON array");
            return 0;
        }
        auto parsed = matjson::parse(text.substr(a, b - a + 1));
        if (!parsed.isOk() || !parsed->isArray()) {
            log::warn("AI output wasn't a valid JSON array");
            return 0;
        }

        // Allowed IDs. Decorate mode: ONLY non-solid deco IDs, so the gameplay never changes.
        std::set<int> allowed;
        if (!m_decorate) allowed = ai::basePalette();
        for (int id : ai::parseIds(ai::setting<std::string>("custom-ids"))) allowed.insert(id);
        for (int id : ai::parseIds(ai::setting<std::string>("deco-ids"))) allowed.insert(id);
        std::set<int> blocked;
        for (int id : ai::parseIds(ai::setting<std::string>("blocked-ids"))) blocked.insert(id);
        bool strict = m_decorate ? true : ai::setting<bool>("strict-ids");

        int minY = m_decorate ? -2 : 0;
        int maxY = m_decorate ? 45 : 60;
        int origin = originFor(sec);

        std::set<std::tuple<int, int, int>> seen;
        int placed = 0;
        int maxObjs = (int)(m_perSection * 1.25f) + 5;

        for (auto& entry : parsed->asArray().unwrapOr({})) {
            if (placed >= maxObjs) break;
            auto v = entry.asArray().unwrapOr({});
            if (v.size() < 3) continue;
            int id = (int)v[0].asInt().unwrapOr(0);
            int gx = (int)v[1].asInt().unwrapOr(-1);
            int gy = (int)v[2].asInt().unwrapOr(-99);
            float rot = v.size() > 3 ? (float)v[3].asDouble().unwrapOr(0.0) : 0.f;
            float scale = v.size() > 4 ? (float)v[4].asDouble().unwrapOr(1.0) : 1.f;

            if (id <= 0 || id > 5000 || blocked.count(id)) continue;
            if (strict && !allowed.count(id)) continue;
            if (gx < 0 || gx >= m_width || gy < minY || gy > maxY) continue;
            if (!seen.insert({ id, gx, gy }).second) continue;
            scale = std::clamp(scale, 0.1f, 4.f);

            float x = (origin + gx) * ai::GRID + ai::GRID / 2.f;
            float y = gy * ai::GRID + ai::GROUND_Y;

            auto obj = lel->createObject(id, CCPoint{ x, y }, false);
            if (!obj) continue;
            obj->setRotation(rot);
            if (std::abs(scale - 1.f) > 0.01f) {
                obj->updateCustomScaleX(scale);
                obj->updateCustomScaleY(scale);
            }
            m_placedObjects->addObject(obj);
            placed++;
        }
        return placed;
    }

public:
    static AIPopup* create() {
        auto ret = new AIPopup();
        if (ret->initAnchored(400.f, 250.f)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};
