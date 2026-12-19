#include "AIPopup.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <random>

// ---- Press ; in the editor to open the AI builder ----
class $modify(AIKeyDispatcher, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(enumKeyCodes key, bool down, bool repeat, double timestamp) {
        if (down && !repeat && key == KEY_Semicolon) {
            auto lel = LevelEditorLayer::get();
            auto scene = CCDirector::get()->getRunningScene();
            if (lel && scene && !scene->getChildByType<AIPopup>(0)) {
                AIPopup::create()->show();
                return true;
            }
        }
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, down, repeat, timestamp);
    }
};

// ---- Editor buttons: "AI" (opens builder) and "Deco" (edge auto-decorate) ----
class $modify(DecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* lel) {
        if (!EditorUI::init(lel)) return false;

        auto menu = CCMenu::create();
        menu->setID("ai-level-builder-menu"_spr);

        auto aiSpr = ButtonSprite::create("AI", 40, true, "goldFont.fnt", "GJ_button_01.png", 30.f, .6f);
        auto aiBtn = CCMenuItemSpriteExtra::create(aiSpr, this, menu_selector(DecoEditorUI::onOpenAI));
        auto decoSpr = ButtonSprite::create("Deco", 40, true, "bigFont.fnt", "GJ_button_04.png", 30.f, .6f);
        auto decoBtn = CCMenuItemSpriteExtra::create(decoSpr, this, menu_selector(DecoEditorUI::onAutoDecorate));

        menu->addChild(aiBtn);
        menu->addChild(decoBtn);
        menu->setLayout(ColumnLayout::create()->setAxisReverse(true)->setGap(4.f));
        auto win = CCDirector::get()->getWinSize();
        menu->setPosition({ 50.f, win.height - 130.f });
        this->addChild(menu, 10);
        return true;
    }

    void onOpenAI(CCObject*) { AIPopup::create()->show(); }

    void onAutoDecorate(CCObject*) {
        auto mod = Mod::get();
        auto ids = ai::parseIds(mod->getSettingValue<std::string>("deco-ids"));
        if (ids.empty()) {
            FLAlertLayer::create("Auto Decorate",
                "Set some <cy>Deco object IDs</c> in the mod's settings first (non-solid deco only!).",
                "OK")->show();
            return;
        }
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("Auto Decorate", "Select some blocks first.", "OK")->show();
            return;
        }

        std::set<std::pair<int, int>> cells;
        std::vector<GameObject*> blocks;
        for (auto obj : CCArrayExt<GameObject*>(selected)) {
            if (obj->m_objectType != GameObjectType::Solid) continue;
            auto p = obj->getPosition();
            cells.insert({ (int)std::round(p.x / ai::GRID), (int)std::round(p.y / ai::GRID) });
            blocks.push_back(obj);
        }
        if (blocks.empty()) {
            FLAlertLayer::create("Auto Decorate", "No solid blocks in your selection.", "OK")->show();
            return;
        }

        float chance   = (float)mod->getSettingValue<double>("chance");
        float minScale = (float)mod->getSettingValue<double>("min-scale");
        float maxScale = (float)mod->getSettingValue<double>("max-scale");
        float jitter   = (float)mod->getSettingValue<double>("jitter");
        float offset   = (float)mod->getSettingValue<double>("edge-offset");
        if (maxScale < minScale) std::swap(minScale, maxScale);

        struct Dir { int dx, dy; float rot; bool on; };
        Dir dirs[4] = {
            { 0,  1,   0.f, mod->getSettingValue<bool>("top")    },
            { 0, -1, 180.f, mod->getSettingValue<bool>("bottom") },
            { -1, 0, 270.f, mod->getSettingValue<bool>("left")   },
            { 1,  0,  90.f, mod->getSettingValue<bool>("right")  },
        };

        static std::mt19937 rng{ std::random_device{}() };
        std::uniform_real_distribution<float> unit(0.f, 1.f);
        std::uniform_int_distribution<size_t> pickId(0, ids.size() - 1);

        int placed = 0;
        for (auto block : blocks) {
            auto p = block->getPosition();
            int cx = (int)std::round(p.x / ai::GRID);
            int cy = (int)std::round(p.y / ai::GRID);
            for (auto& d : dirs) {
                if (!d.on) continue;
                if (cells.count({ cx + d.dx, cy + d.dy })) continue;
                if (unit(rng) > chance) continue;

                float along = (unit(rng) * 2.f - 1.f) * jitter;
                float dist = ai::GRID / 2.f + offset;
                CCPoint pos = p;
                if (d.dx == 0) { pos.x += along; pos.y += d.dy * dist; }
                else           { pos.y += along; pos.x += d.dx * dist; }

                auto deco = m_editorLayer->createObject(ids[pickId(rng)], pos, false);
                if (!deco) continue;
                deco->setRotation(d.rot);
                float s = minScale + unit(rng) * (maxScale - minScale);
                deco->updateCustomScaleX(s);
                deco->updateCustomScaleY(s);
                placed++;
            }
        }
        Notification::create(fmt::format("Placed {} deco objects", placed), NotificationIcon::Success)->show();
    }
};
