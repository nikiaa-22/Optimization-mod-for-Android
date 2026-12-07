#include <Geode/Geode.hpp>
#include <Geode/modify/CCParticleSystem.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

static bool g_noParticles = true;
static bool g_overdraw = false;

$execute {
    g_noParticles = Mod::get()->getSettingValue<bool>("disable-particles");
    g_overdraw = Mod::get()->getSettingValue<bool>("overdraw-view");

    listenForSettingChanges<bool>("disable-particles", [](bool v) {
        g_noParticles = v;
    });
    listenForSettingChanges<bool>("overdraw-view", [](bool v) {
        g_overdraw = v;
    });
}

class $modify(OptParticleSystem, CCParticleSystem) {
    void update(float dt) {
        if (g_noParticles) {
            this->setVisible(false);
            return;
        }
        CCParticleSystem::update(dt);
    }
};

class $modify(OverdrawSprite, CCSprite) {
    void draw() {
        if (!g_overdraw) {
            CCSprite::draw();
            return;
        }
        auto old = this->getBlendFunc();
        this->setBlendFunc({ GL_ONE, GL_ONE });
        CCSprite::draw();
        this->setBlendFunc(old);
    }
};

class $modify(OptPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        auto mod = Mod::get();

        if (mod->getSettingValue<bool>("hide-background") && m_background) {
            m_background->setVisible(false);
        }
        if (mod->getSettingValue<bool>("hide-ground") && m_groundLayer) {
            m_groundLayer->setVisible(false);
        }

        if (mod->getSettingValue<bool>("move-counter") && m_objects && m_uiLayer) {
            int total = m_objects->count();
            int moves = 0;

            CCObject* it = nullptr;
            CCARRAY_FOREACH(m_objects, it) {
                auto obj = static_cast<GameObject*>(it);
                if (obj && obj->m_objectID == 901) {
                    moves++;
                }
            }

            auto label = CCLabelBMFont::create(
                fmt::format("Objects: {} | Move triggers: {}", total, moves).c_str(),
                "bigFont.fnt"
            );
            label->setScale(0.35f);
            auto winSize = CCDirector::get()->getWinSize();
            label->setPosition({ winSize.width / 2, winSize.height - 12.f });
            label->setOpacity(150);
            m_uiLayer->addChild(label, 100);
        }
    }
};
