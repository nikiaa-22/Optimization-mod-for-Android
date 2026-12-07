#include <Geode/Geode.hpp>
#include <Geode/modify/CCParticleSystem.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <string>

using namespace geode::prelude;

static bool g_noParticles = true;
static bool g_overdraw = false;
static bool g_throttle = false;

$on_mod(Loaded) {
    g_noParticles = Mod::get()->getSettingValue<bool>("disable-particles");
    g_overdraw = Mod::get()->getSettingValue<bool>("overdraw-view");
    g_throttle = Mod::get()->getSettingValue<bool>("throttle-visibility");

    listenForSettingChanges<bool>("disable-particles", [](bool v) {
        g_noParticles = v;
    });
    listenForSettingChanges<bool>("overdraw-view", [](bool v) {
        g_overdraw = v;
    });
    listenForSettingChanges<bool>("throttle-visibility", [](bool v) {
        g_throttle = v;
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
        ccBlendFunc old = this->getBlendFunc();
        ccBlendFunc add;
        add.src = GL_ONE;
        add.dst = GL_ONE;
        this->setBlendFunc(add);
        CCSprite::draw();
        this->setBlendFunc(old);
    }
};

class $modify(OptBaseGameLayer, GJBaseGameLayer) {
    void updateVisibility(float dt) {
        if (g_throttle) {
            static int frame = 0;
            frame++;
            if (frame % 2 != 0) return;
        }
        GJBaseGameLayer::updateVisibility(dt);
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

        if (mod->getSettingValue<bool>("move-counter") && m_objects) {
            int total = m_objects->count();
            int moves = 0;

            for (int i = 0; i < total; i++) {
                auto obj = static_cast<GameObject*>(m_objects->objectAtIndex(i));
                if (obj && obj->m_objectID == 901) {
                    moves++;
                }
            }

            std::string text = "Objects: " + std::to_string(total)
                + " | Move triggers: " + std::to_string(moves);

            auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
            label->setScale(0.35f);
            auto winSize = CCDirector::get()->getWinSize();
            label->setPosition({ winSize.width / 2, winSize.height - 12.f });
            label->setOpacity(150);
            this->addChild(label, 100);
        }
    }
};
