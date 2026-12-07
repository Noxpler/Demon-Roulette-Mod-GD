#include "SlotPickerPopup.hpp"
#include "../manager/RouletteManager.hpp"
#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/binding/ButtonSprite.hpp>

using namespace geode::prelude;

SlotPickerPopup* SlotPickerPopup::create(bool saveMode, std::function<void()> onDone) {
    auto* ret = new SlotPickerPopup();

    if (ret && ret->init(saveMode, std::move(onDone))) {
        ret->autorelease();
        return ret;
    }

    delete ret;
    return nullptr;
}

bool SlotPickerPopup::init(bool saveMode, std::function<void()> onDone) {
    if (!Popup::init(330.f, 225.f, "GJ_square02.png")) return false;
    m_saveMode = saveMode;
    m_onDone = std::move(onDone);
    setTitle(saveMode ? "Save to Slot" : "Load Save Slot", "goldFont.fnt", 0.65f, 18.f);

    m_rowsNode = CCNode::create();
    m_mainLayer->addChild(m_rowsNode);

    m_rowsMenu = CCMenu::create();
    m_rowsMenu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(m_rowsMenu);

    rebuildRows();
    return true;
}

void SlotPickerPopup::rebuildRows() {
    m_rowsNode->removeAllChildren();
    m_rowsMenu->removeAllChildren();

    auto* mgr = RouletteManager::get();

    float startY = 148.f;
    float stepY = 48.f;

    for (int slot = 1; slot <= RouletteManager::kSaveSlotCount; ++slot) {

        float y = startY - (slot - 1) * stepY;
        bool hasData = mgr->hasSavedRun(slot);

        auto* rowBg = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
        rowBg->setContentSize({296.f, 40.f});
        rowBg->setColor({0, 0, 0});
        rowBg->setOpacity(110);
        rowBg->setPosition({165.f, y});
        m_rowsNode->addChild(rowBg);

        auto* titleLbl = CCLabelBMFont::create(fmt::format("Slot {}", slot).c_str(), "goldFont.fnt");
        titleLbl->setScale(0.45f);
        titleLbl->setAnchorPoint({0.f, 0.5f});
        titleLbl->setPosition({24.f, y + 8.f});
        m_rowsNode->addChild(titleLbl);

        auto* infoLbl = CCLabelBMFont::create(mgr->getSaveSlotSummary(slot).c_str(), "chatFont.fnt");
        infoLbl->limitLabelWidth(162.f, 0.50f, 0.25f);
        infoLbl->setAnchorPoint({0.f, 0.5f});
        infoLbl->setPosition({24.f, y - 9.f});
        infoLbl->setColor(hasData ? ccColor3B{230, 230, 230} : ccColor3B{150, 150, 150});
        m_rowsNode->addChild(infoLbl);

        auto* actionSpr = ButtonSprite::create(
            m_saveMode ? (hasData ? "Overwrite" : "Save") : "Load",
            "bigFont.fnt",
            m_saveMode ? "GJ_button_01.png" : "GJ_button_02.png",
            0.75f
        );
        actionSpr->setScale(0.48f);

        Ref<SlotPickerPopup> self = this;

        auto* actionBtn = CCMenuItemExt::createSpriteExtra(actionSpr, [self, slot](CCObject*) {
            if (!self) return;

            auto* m = RouletteManager::get();

            if (self->m_saveMode) {
                m->saveManualSnapshot(slot);
                Notification::create(fmt::format("Saved to Slot {}!", slot), NotificationIcon::Success)->show();
            } else {
                if (!m->loadManualSnapshot(slot)) {
                    Notification::create(fmt::format("Slot {} is empty.", slot), NotificationIcon::Warning)->show();

                    return;
                }
                Notification::create(fmt::format("Loaded Slot {}!", slot), NotificationIcon::Success)->show();
            }

            if (self->m_onDone) self->m_onDone();

            self->onClose(nullptr);
        });
        actionBtn->setEnabled(m_saveMode || hasData);

        if (!m_saveMode && !hasData) {
            if (auto* rgba = typeinfo_cast<CCRGBAProtocol*>(actionBtn->getNormalImage())) {
                rgba->setOpacity(110);
            }
        }

        actionBtn->setPosition({hasData ? 242.f : 270.f, y});
        m_rowsMenu->addChild(actionBtn);

        if (hasData) {
            auto* delSpr = CCSprite::createWithSpriteFrameName("GJ_trashBtn_001.png");
            delSpr->setScale(0.55f);

            auto* delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [self, slot](CCObject*) {
                if (!self) return;

                RouletteManager::get()->clearSavedSlot(slot);

                Notification::create(fmt::format("Cleared Slot {}.", slot), NotificationIcon::Info)->show();

                self->rebuildRows();
                if (self->m_onDone) self->m_onDone();
            });
            delBtn->setPosition({296.f, y});

            m_rowsMenu->addChild(delBtn);
        }
    }
}