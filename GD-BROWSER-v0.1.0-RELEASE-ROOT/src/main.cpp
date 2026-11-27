#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

#include "BrowserWindow.hpp"

using namespace geode::prelude;

class $modify(GDBrowserEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) {
            return false;
        }

#if defined(_WIN32)
        auto menu = typeinfo_cast<CCMenu*>(this->getChildByID("playback-menu"));
        if (!menu) {
            log::warn("GD Browser: playback-menu was not found; browser button was not added");
            return true;
        }

        auto sprite = ButtonSprite::create("BROWSER", "bigFont.fnt", "GJ_button_04.png", 0.72f);
        auto button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(GDBrowserEditorUI::onOpenBrowser)
        );
        button->setID("gd-browser-open-button");
        menu->addChild(button);

        if (m_uiItems) {
            m_uiItems->addObject(button);
        }
        menu->updateLayout();
#endif
        return true;
    }

    void onOpenBrowser(CCObject*) {
#if defined(_WIN32)
        gd_browser::openBrowser();
#else
        FLAlertLayer::create("GD Browser", "This first version is Windows-only.", "OK")->show();
#endif
    }
};
