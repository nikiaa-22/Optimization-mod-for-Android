#include <Geode/Geode.hpp>
#include <Geode/modify/CCParticleSystem.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/CCNode.hpp>
#include <Geode/modify/EnhancedGameObject.hpp>
#include <Geode/modify/ParticleGameObject.hpp>
#include <Geode/modify/SpecialAnimGameObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <string>
#include <unordered_set>

using namespace geode::prelude;

static bool g_noParticles = true;
static bool g_overdraw = false;
static bool g_noAnimations = false;
static bool g_cull = false;

$on_mod(Loaded) {
    g_noParticles = Mod::get()->getSettingValue<bool>("disable-particles");
    g_overdraw = Mod::get()->getSettingValue<bool>("overdraw-view");
    g_noAnimations = Mod::get()->getSettingValue<bool>("disable-object-animations");
    g_cull = Mod::get()->getSettingValue<bool>("cull-hidden-deco");

    listenForSettingChanges<bool>("disable-particles", [](bool v) {
        g_noParticles = v;
    });
    listenForSettingChanges<bool>("overdraw-view", [](bool v) {
        g_overdraw = v;
    });
    listenForSettingChanges<bool>("disable-object-animations", [](bool v) {
        g_noAnimations = v;
    });
    listenForSettingChanges<bool>("cull-hidden-deco", [](bool v) {
        g_cull = v;
    });
}

static bool isInsideGameObject(CCNode* node) {
    for (CCNode* n = node; n != nullptr; n = n->getParent()) {
        if (typeinfo_cast<GameObject*>(n)) return true;
    }
    return false;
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
        if (!g_noAnimations || !isInsideGameObject(this)) {
            return CCNode::runAction(action);
        }

        // Looping actions never finish, so skip them entirely.
        if (typeinfo_cast<CCRepeatForever*>(action)) {
            return action;
        }

        auto result = CCNode::runAction(action);
        if (auto interval = typeinfo_cast<CCActionInterval*>(action)) {
            interval->step(0.f);
            interval->step(1000000.f);
        }
        return result;
    }
};

// GD's own synced animations (orbs, electricity, exploding deco, etc.)
class $modify(OptEnhancedObject, EnhancedGameObject) {
    void updateSyncedAnimation(float totalTime, int frameIndex) {
        if (g_noAnimations) return;
        EnhancedGameObject::updateSyncedAnimation(totalTime, frameIndex);
    }

    void updateAnimateOnTrigger(bool animate) {
        if (g_noAnimations && animate) return;
        EnhancedGameObject::updateAnimateOnTrigger(animate);
    }
};

class $modify(OptParticleObject, ParticleGameObject) {
    void updateSyncedAnimation(float totalTime, int frameIndex) {
        if (g_noAnimations) return;
        ParticleGameObject::updateSyncedAnimation(totalTime, frameIndex);
    }

    void updateAnimateOnTrigger(bool animate) {
        if (g_noAnimations && animate) return;
        ParticleGameObject::updateAnimateOnTrigger(animate);
    }
};

class $modify(OptSpecialAnimObject, SpecialAnimGameObject) {
    void updateSyncedAnimation(float totalTime, int frameIndex) {
        if (g_noAnimations) return;
        SpecialAnimGameObject::updateSyncedAnimation(totalTime, frameIndex);
    }
};

class $modify(OptPlayLayer, PlayLayer) {
    struct Fields {
        std::unordered_set<GameObject*> culled;
    };

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!g_cull || !m_objects) return;

        auto winSize = CCDirector::get()->getWinSize();
        auto& culled = m_fields->culled;
        int count = m_objects->count();

        for (int i = 0; i < count; i++) {
            auto obj = static_cast<GameObject*>(m_objects->objectAtIndex(i));
            if (!obj) continue;
            if (obj->m_objectType != GameObjectType::Decoration) continue;

            auto parent = obj->getParent();
            if (!parent) continue;

            CCPoint wp = parent->convertToWorldSpace(obj->getPosition());
            auto size = obj->getContentSize();
            float reach = std::max(
                size.width * std::abs(obj->getScaleX()),
                size.height * std::abs(obj->getScaleY())
            ) * 0.5f + 40.f;

            bool offscreen =
                wp.x < -reach || wp.x > winSize.width + reach ||
                wp.y < -reach || wp.y > winSize.height + reach;
            bool transparent = obj->getOpacity() == 0;

            if (offscreen || transparent) {
                if (obj->isVisible()) {
                    obj->setVisible(false);
                    culled.insert(obj);
                }
            } else if (culled.count(obj)) {
                obj->setVisible(true);
                culled.erase(obj);
            }
        }
    }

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
    }
};
