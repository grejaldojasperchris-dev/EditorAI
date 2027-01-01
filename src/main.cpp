#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/utils/web.hpp>
#include <matjson.hpp>

using namespace geode::prelude;

// Swap this route if your Vercel proxy uses a different path (e.g. /api/generate)
static constexpr const char* AI_PROXY_URL = "https://gemini-key-proxy-eta.vercel.app/api/chat";

static constexpr const char* SYSTEM_PROMPT =
    "You are EditorAI for Geometry Dash. Convert the user's request into a JSON array of objects ONLY. "
    "No markdown, no explanation. Format: [{\"id\":1,\"x\":300,\"y\":15,\"rot\":0,\"scale\":1}]. "
    "Common IDs: 1=block, 8=spike, 35=yellow pad, 36=yellow orb, 12=cube portal, 13=ship portal. "
    "Grid units: 1 block = 30 units. Ground is y=15.";

class EditorAIPopup : public geode::Popup<EditorUI*> {
protected:
    EditorUI* m_editorUI = nullptr;
    TextInput* m_input = nullptr;
    CCLabelBMFont* m_status = nullptr;
    EventListener<web::WebTask> m_listener;

    bool setup(EditorUI* editorUI) override {
        m_editorUI = editorUI;
        this->setTitle("EditorAI");

        auto winSize = m_mainLayer->getContentSize();

        m_input = TextInput::create(winSize.width - 40.f, "e.g. build 5 blocks with a spike");
        m_input->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 15.f });
        m_input->setCommonFilter(CommonFilter::Any);
        m_mainLayer->addChild(m_input);

        m_status = CCLabelBMFont::create("Ready", "bigFont.fnt");
        m_status->setScale(0.4f);
        m_status->setPosition({ winSize.width / 2.f, winSize.height / 2.f - 22.f });
        m_mainLayer->addChild(m_status);

        auto runSpr = ButtonSprite::create("Run AI", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        auto runBtn = CCMenuItemSpriteExtra::create(runSpr, this, menu_selector(EditorAIPopup::onRun));
        auto menu = CCMenu::createWithItem(runBtn);
        menu->setPosition({ winSize.width / 2.f, 34.f });
        m_mainLayer->addChild(menu);

        m_listener.bind([this](web::WebTask::Event* e) {
            if (auto res = e->getValue()) {
                if (!res->ok()) {
                    m_status->setString(fmt::format("HTTP {}", res->code()).c_str());
                    return;
                }
                this->applyAIResponse(res->string().unwrapOr(""));
            }
        });

        return true;
    }

    void onRun(CCObject*) {
        auto prompt = m_input->getString();
        if (prompt.empty()) {
            m_status->setString("Type a command first");
            return;
        }
        m_status->setString("Thinking...");

        matjson::Value body;
        body["prompt"] = std::string(SYSTEM_PROMPT) + "\nUser: " + prompt;

        auto req = web::WebRequest();
        req.bodyJSON(body);
        m_listener.setFilter(req.post(AI_PROXY_URL));
    }

    void applyAIResponse(const std::string& raw) {
        if (!m_editorUI) return;

        auto start = raw.find('[');
        auto end = raw.rfind(']');
        if (start == std::string::npos || end == std::string::npos || end <= start) {
            m_status->setString("Invalid JSON from AI");
            return;
        }

        auto parsed = matjson::parse(raw.substr(start, end - start + 1));
        if (!parsed.isOk() || !parsed.unwrap().isArray()) {
            m_status->setString("JSON Parse Failed");
            return;
        }

        int count = 0;
        for (auto const& item : parsed.unwrap().asArray().unwrap()) {
            int id = item["id"].asInt().unwrapOr(1);
            float x = static_cast<float>(item["x"].asDouble().unwrapOr(300.0));
            float y = static_cast<float>(item["y"].asDouble().unwrapOr(15.0));
            float rot = static_cast<float>(item["rot"].asDouble().unwrapOr(0.0));
            float scale = static_cast<float>(item["scale"].asDouble().unwrapOr(1.0));

            if (auto obj = m_editorUI->createObject(id, ccp(x, y))) {
                obj->setRotation(rot);
                obj->setScale(scale);
                count++;
            }
        }

        m_status->setString(fmt::format("Placed {} objects!", count).c_str());
    }

public:
    static EditorAIPopup* create(EditorUI* editorUI) {
        auto ret = new EditorAIPopup();
        if (ret->initAnchored(320.f, 180.f, editorUI)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(MyEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto spr = ButtonSprite::create("AI", "goldFont.fnt", "GJ_button_05.png", 0.65f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(MyEditorUI::onOpenEditorAI));

        auto menu = CCMenu::createWithItem(btn);
        menu->setID("editor-ai-menu"_spr);
        menu->setPosition({ winSize.width - 42.f, winSize.height - 95.f });
        this->addChild(menu, 100);

        return true;
    }

    void onOpenEditorAI(CCObject*) {
        EditorAIPopup::create(this)->show();
    }
};
