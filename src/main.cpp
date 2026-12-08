        auto director = CCDirector::get();
        if (static_cast<CCNode*>(this) != static_cast<CCNode*>(director->getRunningScene())) {
            CCNode::visit();
            return;
        }
```[span_2](start_span)[span_2](end_span)

### Updated `src/main.cpp`

```cpp
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/OverlayManager.hpp>
#include <Geode/modify/CCParticleSystem.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/CCNode.hpp>
#include <Geode/modify/EnhancedGameObject.hpp>
#include <Geode/modify/ParticleGameObject.hpp>
#include <Geode/modify/SpecialAnimGameObject.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

static bool g_noParticles = true;
static bool g_overdraw = false;
static bool g_noAnimations = false;
static bool g_cull = false;
static bool g_hideHighDetail = false;
static bool g_hideGlow = false;
static float g_cullMargin = 300.f;
static float g_renderScale = 1.f;

// ---------------------------------------------------------------- settings

$on_mod(Loaded) {
    auto mod = Mod::get();
    g_noParticles = mod->getSettingValue<bool>("disable-particles");
    g_overdraw = mod->getSettingValue<bool>("overdraw-view");
    g_noAnimations = mod->getSettingValue<bool>("disable-object-animations");
    g_cull = mod->getSettingValue<bool>("cull-hidden-deco");
    g_hideHighDetail = mod->getSettingValue<bool>("hide-high-detail");
    g_hideGlow = mod->getSettingValue<bool>("hide-glow");
    g_cullMargin = static_cast<float>(mod->getSettingValue<int64_t>("cull-margin"));
    g_renderScale = static_cast<float>(mod->getSettingValue<int64_t>("render-scale")) / 100.f;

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
    listenForSettingChanges<bool>("hide-high-detail", [](bool v) {
        g_hideHighDetail = v;
    });
    listenForSettingChanges<bool>("hide-glow", [](bool v) {
        g_hideGlow = v;
    });
    listenForSettingChanges<int64_t>("cull-margin", [](int64_t v) {
        g_cullMargin = static_cast<float>(v);
    });
    listenForSettingChanges<int64_t>("render-scale", [](int64_t v) {
        g_renderScale = static_cast<float>(v) / 100.f;
    });
    listenForSettingChanges<bool>("show-bubble", [](bool v) {
        if (auto b = OverlayManager::get()->getChildByID("lite-bubble")) {
            b->setVisible(v);
        }
    });
}

static bool isInsideGameObject(CCNode* node) {
    for (CCNode* n = node; n != nullptr; n = n->getParent()) {
        if (typeinfo_cast<GameObject*>(n)) return true;
    }
    return false;
}

// ---------------------------------------------------------------- quick menu panel

class LitePanel : public geode::Popup {
public:
    static inline LitePanel* s_open = nullptr;

    static LitePanel* create() {
        auto ret = new LitePanel();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

protected:
    CCLabelBMFont* m_scaleLabel = nullptr;
    CCLabelBMFont* m_limitLabel = nullptr;

    ~LitePanel() {
        if (s_open == this) s_open = nullptr;
    }

    bool init() {
        if (!Popup::init(390.f, 280.f)) return false;
        this->setTitle("Lite Optimizer");
        s_open = this;

        auto mod = Mod::get();
        auto win = CCDirector::get()->getWinSize();
        float cx = win.width / 2.f;
        float cy = win.height / 2.f;

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        menu->setTouchPriority(-520);
        this->addChild(menu, 10);

        struct Row { const char* key; const char* label; };
        static const Row rows[] = {
            { "disable-particles", "Particles Off" },
            { "disable-object-animations", "No Animations" },
            { "hide-glow", "Hide Glow" },
            { "hide-high-detail", "Hide High Detail" },
            { "cull-hidden-deco", "Cull Offscreen" },
            { "hide-background", "Hide Background" },
            { "hide-ground", "Hide Ground" },
            { "hide-stacked-deco", "Hide Stacked Deco" },
            { "overdraw-view", "Overdraw View" },
            { "move-counter", "Object Counter" },
        };

        for (int i = 0; i < 10; i++) {
            int col = i / 5;
            int row = i % 5;
            float x = cx - 170.f + col * 180.f;
            float y = cy + 82.f - row * 28.f;

            auto toggler = CCMenuItemToggler::createWithStandardSprites(
                this, menu_selector(LitePanel::onToggle), 0.5f
            );
            toggler->setID(rows[i].key);
            toggler->toggle(mod->getSettingValue<bool>(rows[i].key));
            toggler->setPosition({ x, y });
            menu->addChild(toggler);

            auto label = CCLabelBMFont::create(rows[i].label, "bigFont.fnt");
            label->setScale(0.38f);
            label->setAnchorPoint({ 0.f, 0.5f });
            label->setPosition({ x + 16.f, y });
            this->addChild(label, 10);
        }

        // Steppers
        this->addStepper(menu, "Render Scale", cy - 62.f, 1, 2, &m_scaleLabel);
        this->addStepper(menu, "Repeat Deco Limit", cy - 90.f, 3, 4, &m_limitLabel);

        auto note = CCLabelBMFont::create(
            "Most options apply when a level loads. Render scale: levels only.",
            "chatFont.fnt"
        );
        note->setScale(0.45f);
        note->setPosition({ cx, cy - 112.f });
        this->addChild(note, 10);

        auto credit = CCLabelBMFont::create("Made by nikiaa & Claude", "goldFont.fnt");
        credit->setScale(0.35f);
        credit->setPosition({ cx, cy - 128.f });
        this->addChild(credit, 10);

        this->refreshLabels();
        return true;
    }

    void addStepper(
        CCMenu* menu, char const* text, float y, int minusTag, int plusTag,
        CCLabelBMFont** valueLabel
    ) {
        auto win = CCDirector::get()->getWinSize();
        float cx = win.width / 2.f;

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(0.4f);
        label->setAnchorPoint({ 0.f, 0.5f });
        label->setPosition({ cx - 170.f, y });
        this->addChild(label, 10);

        auto minusSpr = ButtonSprite::create("-", 28, true, "bigFont.fnt", "GJ_button_01.png", 28.f, 0.7f);
        auto minus = CCMenuItemSpriteExtra::create(minusSpr, this, menu_selector(LitePanel::onStep));
        minus->setTag(minusTag);
        minus->setPosition({ cx + 30.f, y });
        menu->addChild(minus);

        auto plusSpr = ButtonSprite::create("+", 28, true, "bigFont.fnt", "GJ_button_01.png", 28.f, 0.7f);
        auto plus = CCMenuItemSpriteExtra::create(plusSpr, this, menu_selector(LitePanel::onStep));
        plus->setTag(plusTag);
        plus->setPosition({ cx + 130.f, y });
        menu->addChild(plus);

        auto value = CCLabelBMFont::create("0", "bigFont.fnt");
        value->setScale(0.45f);
        value->setPosition({ cx + 80.f, y });
        this->addChild(value, 10);
        *valueLabel = value;
    }

    void refreshLabels() {
        auto mod = Mod::get();
        int64_t scale = mod->getSettingValue<int64_t>("render-scale");
        int64_t limit = mod->getSettingValue<int64_t>("repeat-deco-limit");

        std::string scaleText = std::to_string(scale) + "%";
        std::string limitText = limit == 0 ? std::string("Off") : std::to_string(limit);

        if (m_scaleLabel) m_scaleLabel->setString(scaleText.c_str());
        if (m_limitLabel) m_limitLabel->setString(limitText.c_str());
    }

    void onToggle(CCObject* sender) {
        auto toggler = static_cast<CCMenuItemToggler*>(sender);
        std::string key(toggler->getID());
        bool nowOn = !toggler->isToggled();
        Mod::get()->setSettingValue<bool>(key, nowOn);
    }

    void onStep(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        auto mod = Mod::get();

        if (tag == 1 || tag == 2) {
            int64_t v = mod->getSettingValue<int64_t>("render-scale");
            v += (tag == 2) ? 10 : -10;
            v = std::clamp<int64_t>(v, 25, 100);
            mod->setSettingValue<int64_t>("render-scale", v);
        }
        else {
            int64_t v = mod->getSettingValue<int64_t>("repeat-deco-limit");
            v += (tag == 4) ? 1 : -1;
            v = std::clamp<int64_t>(v, 0, 100);
            mod->setSettingValue<int64_t>("repeat-deco-limit", v);
        }
        this->refreshLabels();
    }
};

// ---------------------------------------------------------------- floating bubble

class LiteBubble : public CCLayer {
protected:
    CCSprite* m_spr = nullptr;
    bool m_down = false;
    bool m_moved = false;
    CCPoint m_startTouch;
    CCPoint m_startPos;

    bool init() override {
        if (!CCLayer::init()) return false;

        m_spr = CCSprite::createWithSpriteFrameName("GJ_button_01.png");
        m_spr->setScale(0.75f);
        m_spr->setOpacity(200);

        auto label = CCLabelBMFont::create("LO", "bigFont.fnt");
        label->setScale(0.55f);
        auto size = m_spr->getContentSize();
        label->setPosition({ size.width / 2.f, size.height / 2.f });
        m_spr->addChild(label);

        auto win = CCDirector::get()->getWinSize();
        float x = Mod::get()->getSavedValue<float>("bubble-x", 30.f);
        float y = Mod::get()->getSavedValue<float>("bubble-y", win.height - 60.f);
        m_spr->setPosition({ x, y });
        this->addChild(m_spr);

        this->setTouchEnabled(true);
        return true;
    }

    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this, -401, true);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!this->isVisible() || !m_spr) return false;

        CCPoint p = this->convertToNodeSpace(touch->getLocation());
        float radius = m_spr->getScaledContentSize().width * 0.5f + 6.f;
        if (ccpDistance(p, m_spr->getPosition()) > radius) return false;

        m_down = true;
        m_moved = false;
        m_startTouch = p;
        m_startPos = m_spr->getPosition();
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_down) return;

        CCPoint p = this->convertToNodeSpace(touch->getLocation());
        if (!m_moved && ccpDistance(p, m_startTouch) < 10.f) return;
        m_moved = true;

        auto win = CCDirector::get()->getWinSize();
        float r = m_spr->getScaledContentSize().width * 0.5f;
        CCPoint np = ccpAdd(m_startPos, ccpSub(p, m_startTouch));
        np.x = std::clamp(np.x, r, win.width - r);
        np.y = std::clamp(np.y, r, win.height - r);
        m_spr->setPosition(np);
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        if (!m_down) return;
        m_down = false;

        if (m_moved) {
            auto pos = m_spr->getPosition();
            Mod::get()->setSavedValue<float>("bubble-x", pos.x);
            Mod::get()->setSavedValue<float>("bubble-y", pos.y);
            return;
        }

        if (!LitePanel::s_open) {
            if (auto panel = LitePanel::create()) {
                panel->show();
            }
        }
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        m_down = false;
    }

public:
    static LiteBubble* create() {
        auto ret = new LiteBubble();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

static void ensureBubble() {
    auto overlay = OverlayManager::get();
    if (overlay->getChildByID("lite-bubble")) return;

    if (auto bubble = LiteBubble::create()) {
        bubble->setID("lite-bubble");
        bubble->setVisible(Mod::get()->getSettingValue<bool>("show-bubble"));
        overlay->addChild(bubble, 1000);
    }
}

class $modify(OptMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        ensureBubble();
        return true;
    }
};

// ---------------------------------------------------------------- rendering hooks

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

static CCRenderTexture* s_rt = nullptr;
static int s_rtW = 0;
static int s_rtH = 0;

static void releaseRT() {
    if (s_rt) {
        s_rt->release();
        s_rt = nullptr;
    }
    s_rtW = 0;
    s_rtH = 0;
}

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

    // Render scale: draw the whole running scene into a smaller texture, then stretch it.
    void visit() {
        if (g_renderScale >= 0.99f && !s_rt) {
            CCNode::visit();
            return;
        }

        auto director = CCDirector::get();
        if (static_cast<CCNode*>(this) != static_cast<CCNode*>(director->getRunningScene())) {
            CCNode::visit();
            return;
        }

        if (g_renderScale >= 0.99f) {
            releaseRT();
            CCNode::visit();
            return;
        }

        if (!PlayLayer::get()) {
            CCNode::visit();
            return;
        }

        auto win = director->getWinSize();
        float want = std::clamp(g_renderScale, 0.25f, 1.f);
        int w = std::max(1, static_cast<int>(std::round(win.width * want)));
        int h = std::max(1, static_cast<int>(std::round(win.height * want)));

        if (!s_rt || s_rtW != w || s_rtH != h) {
            releaseRT();
            s_rt = CCRenderTexture::create(w, h, kCCTexture2DPixelFormat_RGBA8888, 0x88F0);
            if (!s_rt) {
                CCNode::visit();
                return;
            }
            s_rt->retain();
            s_rtW = w;
            s_rtH = h;
        }

        float sx = static_cast<float>(w) / win.width;
        float sy = static_cast<float>(h) / win.height;

        auto oldPos = this->getPosition();
        float oldSX = this->getScaleX();
        float oldSY = this->getScaleY();

        s_rt->begin();
        s_rt->clear(0.f, 0.f, 0.f, 1.f);

        this->setScaleX(sx);
        this->setScaleY(sy);
        this->setPosition({ win.width / 2.f * (1.f - sx), win.height / 2.f * (1.f - sy) });
        CCNode::visit();
        this->setScaleX(oldSX);
        this->setScaleY(oldSY);
        this->setPosition(oldPos);

        s_rt->end();

        s_rt->setPosition({ win.width / 2.f, win.height / 2.f });
        s_rt->setScaleX(1.f / sx);
        s_rt->setScaleY(1.f / sy);
        s_rt->visit();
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

// ---------------------------------------------------------------- level hooks

class $modify(OptPlayLayer, PlayLayer) {
    struct Fields {
        std::vector<GameObject*> decoration;
        std::vector<GameObject*> highDetail;
        std::vector<GameObject*> glow;
        std::vector<GameObject*> limited;
        std::unordered_set<GameObject*> culled;
        int frame = 0;
    };

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto fields = m_fields.self();
        bool hasLimited = !fields->limited.empty();

        if (!g_cull && !g_hideHighDetail && !g_hideGlow && !hasLimited) return;

        fields->frame++;
        if (fields->frame % 3 != 0) return;

        // Repeated deco over the limit: keep them hidden.
        if (hasLimited) {
            for (auto obj : fields->limited) {
                if (obj->isVisible()) obj->setVisible(false);
            }
        }

        // High detail decoration: hide, re-hide if GD shows it again.
        if (g_hideHighDetail) {
            for (auto obj : fields->highDetail) {
                if (obj->isVisible()) obj->setVisible(false);
            }
        }

        // Glow sprites.
        if (g_hideGlow) {
            for (auto obj : fields->glow) {
                if (obj->m_glowSprite && obj->m_glowSprite->isVisible()) {
                    obj->m_glowSprite->setVisible(false);
                }
            }
        }

        // Cheap camera-rect culling in object layer space (no matrix math per object).
        if (g_cull && m_objectLayer && std::abs(m_objectLayer->getRotation()) < 0.5f) {
            auto winSize = CCDirector::get()->getWinSize();
            CCPoint lp = m_objectLayer->getPosition();
            float s = m_objectLayer->getScale();
            if (s < 0.01f) s = 1.f;

            float minX = (-lp.x) / s - g_cullMargin;
            float maxX = (winSize.width - lp.x) / s + g_cullMargin;
            float minY = (-lp.y) / s - g_cullMargin;
            float maxY = (winSize.height - lp.y) / s + g_cullMargin;

            for (auto obj : fields->decoration) {
                CCPoint p = obj->getPosition();
                bool offscreen = p.x < minX || p.x > maxX || p.y < minY || p.y > maxY;
                bool transparent = obj->getOpacity() == 0;

                if (offscreen || transparent) {
                    if (obj->isVisible()) {
                        obj->setVisible(false);
                        fields->culled.insert(obj);
                    }
                } else if (!fields->culled.empty() && fields->culled.count(obj)) {
                    obj->setVisible(true);
                    fields->culled.erase(obj);
                }
            }
        }
    }

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        auto mod = Mod::get();
        auto fields = m_fields.self();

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

        // Repeated deco limit: per object ID, per area, keep the first N and hide the rest.
        std::unordered_set<GameObject*> limitedSet;
        int limit = static_cast<int>(mod->getSettingValue<int64_t>("repeat-deco-limit"));
        if (limit > 0 && m_objects) {
            float area = static_cast<float>(mod->getSettingValue<int64_t>("repeat-deco-area"));
            if (area < 50.f) area = 50.f;

            std::unordered_map<uint64_t, int> counts;
            int count = m_objects->count();

            for (int i = 0; i < count; i++) {
                auto obj = static_cast<GameObject*>(m_objects->objectAtIndex(i));
                if (!obj) continue;
                if (obj->m_objectType != GameObjectType::Decoration) continue;
                if (obj->m_groups) continue;

                auto pos = obj->getPosition();
                int cx = static_cast<int>(std::floor(pos.x / area));
                int cy = static_cast<int>(std::floor(pos.y / area));

                uint64_t key =
                    (static_cast<uint64_t>(static_cast<uint32_t>(obj->m_objectID)) << 44) ^
                    (static_cast<uint64_t>(static_cast<uint32_t>(cx) & 0x3FFFFF) << 22) ^
                    static_cast<uint64_t>(static_cast<uint32_t>(cy) & 0x3FFFFF);

                int n = ++counts[key];
                if (n > limit) {
                    obj->setVisible(false);
                    fields->limited.push_back(obj);
                    limitedSet.insert(obj);
                }
            }
        }

        // Build object lists once so the per-frame work stays cheap.
        if (m_objects) {
            int count = m_objects->count();
            for (int i = 0; i < count; i++) {
                auto obj = static_cast<GameObject*>(m_objects->objectAtIndex(i));
                if (!obj) continue;

                if (obj->m_objectType == GameObjectType::Decoration &&
                    !limitedSet.count(obj)) {
                    if (obj->m_isHighDetail) {
                        fields->highDetail.push_back(obj);
                    } else {
                        fields->decoration.push_back(obj);
                    }
                }
                if (obj->m_glowSprite) {
                    fields->glow.push_back(obj);
                }
            }
        }
    }
};
```[span_3](start_span)[span_3](end_span)

Push this to your repository and check the workflow run—if another compiler error shows up, paste it here and we will tackle the next one.
