#include <Geode/Geode.hpp>
#include <Geode/modify/CCParticleSystem.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/CCNode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <string>
#include <unordered_set>

using namespace geode::prelude;

static bool g_noParticles = true;
static bool g_overdraw = false;
static bool g_noAnimations = false;

$on_mod(Loaded) {
    g_noParticles = Mod::get()->getSettingValue<bool>("disable-particles");
    g_overdraw = Mod::get()->getSettingValue<bool>("overdraw-view");
    g_noAnimations = Mod::get()->getSettingValue<bool>("disable-object-animations");

    listenForSettingChanges<bool>("disable-particles", [](bool v) {
        g_noParticles = v;
    });
    listenForSettingChanges<bool>("overdraw-view", [](bool v) {
        g_overdraw = v;
    });
    listenForSettingChanges<bool>("disable-object-animations", [](bool v) {
        g_noAnimations = v;
    });
}

static bool isInsideGameObject(CCNode* node) {
    for (CCNode* n = node; n != nullptr; n = n->getParent()) {
        if (typeinfo_cast<GameObject*>(n)) return true;
    }
    return false;
}

static void stopActionsRecursive(CCNode* node) {
    if (!node) return;
    node->stopAllActions();
    auto children = node->getChildren();
    if (!children) return;
    for (auto child : CCArrayExt<CCNode*>(children)) {
        stopActionsRecursive(child);
    }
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

class $modify(OptNode, CCNode) {
    CCAction* runAction(CCAction* action) {
        if (g_noAnimations && isInsideGameObject(this)) {
            return action;
        }
        return CCNode::runAction(action);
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

        if (mod->getSettingValue<bool>("hide-stacked-deco") && m_objects) {
            std::unordered_set<std::string> seen;
            int count = m_objects->count();

            for (int i = 0; i < count; i++) {
                auto obj = static_cast<GameObject*>(m_objects->objectAtIndex(i));
                if (!obj) continue;
                if (obj->m_objectType != GameObjectType::Decoration) continue;
                if (obj->m_groups) continue;

                auto pos = obj->getPosition();
                std::string key =
                    std::to_string(obj->m_objectID) + "|" +
                    std::to_string(static_cast<int>(pos.x * 2.f)) + "|" +
                    std::to_string(static_cast<int>(pos.y * 2.f)) + "|" +
                    std::to_string(static_cast<int>(obj->getRotation())) + "|" +
                    std::to_string(static_cast<int>(obj->getScaleX() * 100.f)) + "|" +
                    std::to_string(static_cast<int>(obj->getScaleY() * 100.f));

                if (!seen.insert(key).second) {
                    obj->setVisible(false);
                }
            }
        }

        if (mod->getSettingValue<bool>("disable-object-animations") && m_objects) {
            int count = m_objects->count();
            for (int i = 0; i < count; i++) {
                auto obj = static_cast<GameObject*>(m_objects->objectAtIndex(i));
                if (obj) stopActionsRecursive(obj);
            }
        }
    }
};
