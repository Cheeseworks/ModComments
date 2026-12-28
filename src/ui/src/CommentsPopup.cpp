#include "../CommentsPopup.hpp"

#include <cw.h>

#include <rhatt/prelude.h>

#include <cue/PlayerIcon.hpp>

#include <Geode/Geode.hpp>

using namespace geode::prelude;
using namespace cw::modcmmts;

namespace cw::modcmmts {
    namespace impl {
#ifdef CW_TESTING
#define CW_MC_COMMENT_WAIT 2
#define CW_MC_REFRESH_WAIT 1
#else
#define CW_MC_COMMENT_WAIT 30
#define CW_MC_REFRESH_WAIT 2
#endif

        static constexpr uint8_t COMMENT_WAIT = CW_MC_COMMENT_WAIT;
        static constexpr uint8_t REFRESH_WAIT = CW_MC_REFRESH_WAIT;

        static constexpr uint8_t MAX_COMMENT_CHARS = 192;

        static geode::utils::StringMap<GeodeMod> INDEXED_MODS;

        static bool isBanned() noexcept {
            return SelfDirector::get()->isBanned();
        }

        static bool isStaff() noexcept {
            return SelfDirector::get()->isStaff();
        }

        static bool isDev() noexcept {
            return SelfDirector::get()->isDev();
        }
    };
};

Result<CommentRequest> matjson::Serialize<CommentRequest>::fromJson(matjson::Value const& value) {
    CommentRequest out;

    GEODE_UNWRAP_INTO(out.modId, value["mod"].asString());
    GEODE_UNWRAP_INTO(out.content, value["content"].asString());
    GEODE_UNWRAP_INTO(out.icons, value["icons"].as<UserIcons>());

    return Ok(std::move(out));
}

matjson::Value matjson::Serialize<CommentRequest>::toJson(CommentRequest const& value) {
    Value out;
    out["mod"] = value.modId;
    out["content"] = value.content;
    out["icons"] = value.icons;

    return out;
}

std::string CommentModNode::getModName() const {
    return m_dataOk ? m_data.versions[0].name : Loader::get()->getInstalledMod(m_id)->getName().c_str();
}

std::vector<std::string> CommentModNode::getModDevs() const {
    std::vector<std::string> out;

    if (m_dataOk) {
        out.reserve(m_data.developers.size());
        for (auto const& dev : m_data.developers) out.push_back(dev.displayName);
    } else {
        out = Loader::get()->getInstalledMod(m_id)->getDevelopers();
    };

    return out;
}

bool CommentModNode::init(std::string id, std::optional<GeodeMod> mod) {
    m_id = std::move(id);

    if (mod.has_value()) {
        m_dataOk = true;
        m_data = std::move(*mod);
    };

    if (!CCNode::init()) return false;

    auto layout = cw::layout::createRow();

    setAnchorPoint({ 0.5f, 1.0f });
    setLayout(layout);

    if (m_dataOk) {
        auto icon = LazySprite::create({ 18.75f, 18.75f });
        icon->setID("logo");
        icon->setAutoResize(true);
        icon->setAnchorPoint({ 0.5, 0.5 });

        icon->setLoadCallback([this, icon](Result<> res) {
            if (res.isOk()) cue::rescaleToMatch(icon, 18.75f);
            updateLayout();
        });

        addChild(icon);

        icon->loadFromUrl(fmt::format("https://api.geode-sdk.org/v1/mods/{}/logo", m_id));
    } else {
        auto icon = createModLogo(Loader::get()->getInstalledMod(m_id));
        icon->setID("logo");

        cue::rescaleToMatch(icon, 18.75f);

        addChild(icon);
    };

    auto name = Label::create(getModName(), cw::font::big);
    name->setID("name");
    name->setAnchorPoint({ 0, 0.5 });
    name->setLimitLabelWidth(165.0f, 0.525f);

    addChild(name);

    std::string devsText;
    auto const devList = getModDevs();

    if (devList.size() > 2) {
        devsText = fmt::format("{} + {} more", devList[0], devList.size() - 1);
    } else if (devList.size() > 1) {
        devsText = fmt::format("{} & {}", devList[0], devList[1]);
    } else {
        devsText = devList[0];
    };

    auto devs = Label::create(std::move(devsText), cw::font::gold);
    devs->setID("developers");
    devs->setAnchorPoint({ 0, 0.5 });
    devs->setLimitLabelWidth(100.0f, 0.425f);

    addChild(devs);

    updateLayout();

    return true;
}

CommentModNode* CommentModNode::create(std::string id, std::optional<GeodeMod> mod) {
    auto ret = new CommentModNode();
    if (ret->init(std::move(id), std::move(mod))) {
        ret->autorelease();
        return ret;
    };

    delete ret;
    return nullptr;
}

asp::Instant CommentsPopup::s_lastComment;
asp::Instant CommentsPopup::s_lastRefresh;

bool CommentsPopup::showInput() const {
    return argon::signedIn() && (Loader::get()->isModInstalled(m_modId) && !m_locked && (impl::isDev() || !m_devOnly));
}

arc::Future<cw::WebRes> CommentsPopup::getGeodeData() {
    co_return cw::request::parse(co_await cw::request::base().get(fmt::format("https://api.geode-sdk.org/v1/mods/{}", m_modId)));
}

arc::Future<cw::WebRes> CommentsPopup::deleteComment(uint64_t id) {
    CW_ARGON_UNWRAP(auto token);

    auto req = (co_await request::withAuthCo(std::move(token)))
                   .param("comment", id);

    co_return cw::request::parse(co_await req.send("DELETE", "/v2/comments/delete"_api));
}

arc::Future<cw::WebRes> CommentsPopup::reportComment(uint64_t id, std::string reason) {
    CW_ARGON_UNWRAP(auto token);

    matjson::Value body;
    body["comment"] = id;
    body["reason"] = std::move(reason);

    auto req = (co_await request::withAuthCo(std::move(token)))
                   .bodyJSON(body);

    co_return cw::request::parse(co_await req.post("/v2/reports/send"_api));
}

arc::Future<cw::WebRes> CommentsPopup::banCommentUser(int id, std::string reason, asp::Duration duration) {
    CW_ARGON_UNWRAP(auto token);

    matjson::Value body;
    body["account_id"] = id;
    body["reason"] = std::move(reason);
    body["duration"] = duration.seconds();

    auto req = (co_await request::withAuthCo(std::move(token)))
                   .bodyJSON(body);

    co_return cw::request::parse(co_await req.post("/v2/bans/ban"_api));
}

arc::Future<cw::WebRes> CommentsPopup::lockComments(bool lock) {
    CW_ARGON_UNWRAP(auto token);

    matjson::Value body;
    body["mod"] = m_modId;
    body["locked"] = lock;

    auto req = (co_await request::withAuthCo(std::move(token)))
                   .bodyJSON(body);

    co_return cw::request::parse(co_await req.put("/v2/comments/lock"_api));
}

constexpr ZStringView CommentsPopup::getSortString(SortOption type) const noexcept {
    switch (type) {
        default: [[fallthrough]];

        case SortOption::Recent: return "recent";
        case SortOption::Likes: return "likes";
    };
}

arc::Future<cw::WebRes> CommentsPopup::getComments() {
    auto req = cw::request::base()
                   .param("mod", m_modId)
                   .param("page", m_page)
                   .param("sort_by", getSortString(m_sortBy));

    co_return cw::request::parse(co_await req.get("/v2/comments/get"_api));
}

arc::Future<cw::WebRes> CommentsPopup::sendComment(std::string content) {
    CW_ARGON_UNWRAP(auto token);

    matjson::Value body;
    body["mod"] = m_modId;
    body["content"] = std::move(content);
    body["icons"] = co_await players::getUserIconsCo();

    auto req = (co_await request::withAuthCo(std::move(token)))
                   .bodyJSON(body);

    co_return cw::request::parse(co_await req.post("/v2/comments/send"_api));
}

void CommentsPopup::setupCommentInterface() {
    cue::resetNode(m_cmmtBorder);

    m_cmmtBorder = cue::createBackground(
        { m_mainLayer->getContentWidth() - 75.0f, m_mainLayer->getContentHeight() - 40.0f },
        {
            .opacity = 255,
            .texture = "black-square.png"_gode,
            .zOrder = 1,
            .id = "",
        }
    );
    m_cmmtBorder->setAnchorPoint({ 0.5, 0 });

    m_mainLayer->addChildAtPosition(m_cmmtBorder, Anchor::Bottom, { 0.0f, 8.75f });

    m_loading = LoadingSpinner::create(50.0f);
    m_loading->setID("loading-circle");
    m_loading->setVisible(false);

    m_cmmtBorder->addChildAtPosition(m_loading, Anchor::Center);

    auto isShowInput = showInput();

    m_commentList = ScrollLayer::create({ m_cmmtBorder->getScaledContentWidth() - 12.5f, m_cmmtBorder->getScaledContentHeight() - (isShowInput ? 45.0f : (impl::isStaff() ? 57.5f : 22.5f)) });
    m_commentList->setID("comment-list");
    m_commentList->ignoreAnchorPointForPosition(false);

    m_commentList->m_contentLayer->setLayout(ScrollLayer::createDefaultListLayout(3.25f));

    m_cmmtBorder->addChildAtPosition(m_commentList, Anchor::Top, { 0.0f, -5.0f }, { 0.5f, 1.0f });

    m_commentList->m_contentLayer->updateLayout();
    m_commentList->scrollToTop();

    m_errLabel = Label::create("Something went wrong...", cw::font::gold);
    m_errLabel->setID("error-label");
    m_errLabel->setZOrder(9);
    m_errLabel->setScale(0.475f);
    m_errLabel->setAlignment(Label::Alignment::Center);
    m_errLabel->setVisible(false);

    m_cmmtBorder->addChildAtPosition(m_errLabel, Anchor::Center);

    auto sendMenuLayout = cw::layout::createRow(5.0f, true)
                              ->setMainAxisAlignment(MainAxisAlignment::Between);

    m_commentMenu = CCNode::create();
    m_commentMenu->setID("send-container");
    m_commentMenu->setContentSize({ m_commentList->getScaledContentWidth(), 25.0f });
    m_commentMenu->setLayout(sendMenuLayout);

    m_cmmtBorder->addChildAtPosition(m_commentMenu, Anchor::Bottom, { 0.0f, 5.0f }, { 0.5f, 0.0f });

    auto sendBtn = Button::createWithNode(
        EditorButtonSprite::createWithSpriteFrameName(
            "particle_206_001.png",
            0.875f,
            m_geodeTheme ? EditorBaseColor::LightBlue : EditorBaseColor::Green
        ),
        [this, isShowInput](Button* sender) {
            if (isShowInput) onSend(sender);
        }
    );
    sendBtn->setID("send-comment-btn");
    sendBtn->setEnabled(impl::isStaff() || isShowInput);

    cue::rescaleToMatch(sendBtn, 26.25f);

    m_commentMenu->addChild(sendBtn);

    m_inputBox = TextInput::create(m_cmmtBorder->getScaledContentWidth() - sendBtn->getScaledContentWidth(), "Share your thoughts...", cw::font::chat);
    m_inputBox->setID("comment-text-input");
    m_inputBox->setScale(0.925f);
    m_inputBox->setMaxCharCount(impl::MAX_COMMENT_CHARS);
    m_inputBox->setAlignment(Label::Alignment::Left);
    m_inputBox->setCommonFilter(CommonFilter::Any);
    m_inputBox->setContentHeight(m_inputBox->getScaledContentHeight() * 2.0f);
    m_inputBox->setDisplayEmojis(true);

    m_inputBox->setKeyboardOffsetCallback([this](float offset) {
        m_mainLayer->runAction(
            CCEaseSineOut::create(
                CCMoveTo::create(0.375f, { m_mainLayer->getPositionX(), m_mainLayer->getPositionY() + offset + 2.5f })
            )
        );
    });

    m_inputBox->setKeyboardHideCallback([this]() {
        m_mainLayer->runAction(
            CCEaseSineOut::create(
                CCMoveTo::create(0.375f, { m_mainLayer->getPositionX(), getContentHeight() / 2.0f })
            )
        );
    });

    createInputLimitLabel(impl::MAX_COMMENT_CHARS);

    setMildLimitWarning(96);
    setModerateLimitWarning(156);

    m_commentMenu->addChild(m_inputBox);

    m_commentMenu->setVisible(impl::isStaff() || isShowInput);

    m_commentMenu->updateLayout();

    if (!isShowInput) {
        auto reason = [this]() -> std::string {
            if (!argon::signedIn()) return "<cy>Log in</c> to <cg>post comments</c>!";
            if (impl::isBanned()) return "You've been <cr>banned</c> from commenting.";

            if (m_locked) return "This comment section has been <cr>locked</c> by staff.";
            if (m_devOnly) return "Only <cp>mod developers</c> can <cy>comment on this mod</c>.";

            if (!Loader::get()->isModInstalled(m_modId)) return "<cy>Install this mod</c> if you'd like to <cg>post comments</c> here!";

            return "<cr>Unknown error</c>";
        }();

        auto reasonLabel = Label::createRich(
            std::move(reason),
            cw::font::chat
        );
        reasonLabel->setScale(0.675f);
        reasonLabel->setAlignment(Label::Alignment::Center);

        m_cmmtBorder->addChildAtPosition(reasonLabel, Anchor::Bottom, { 0.0f, 4.25f + (impl::isStaff() ? m_commentMenu->getScaledContentHeight() + 3.75f : 0.0f) }, { 0.5f, 0.0f });
    };

    m_inputBox->setEnterCallback([this, sendBtn](auto) {
        onSend(sendBtn);
    });
}

void CommentsPopup::updatePageLabel() {
    m_pageLabel->setText(fmt::format("Page {}/{} ({} Total)", m_page, m_maxPage, m_maxComments));
    m_pageBtnLabel->setText(cw::fmtNum(m_page));
}

void CommentsPopup::refreshComments(bool skipCooldown) {
    if (!skipCooldown) {
        auto elapsed = s_lastRefresh.elapsed().seconds();
        if (elapsed < impl::REFRESH_WAIT) return;
    };

    s_lastRefresh = asp::Instant::now();

    m_commentList->setVisible(false);
    m_commentMenu->setVisible(false);

    m_pageNextBtn->setEnabled(false);
    m_pagePrevBtn->setEnabled(false);

    m_refreshBtn->setVisible(false);
    m_loading->setVisible(true);
    m_errLabel->setVisible(false);

    m_commentList->m_contentLayer->removeAllChildren();

    m_commentTask.spawn(
        getComments(),
        [this](cw::WebRes res) {
            if (res.isOk()) {
                auto const fallback = [code = res.getCode()](std::string_view err) {
                    Notification::create(fmt::format("Comments failed to load ({})", code), NotificationIcon::Error);
                    log::error("{}: {}", code, err);
                };

                m_locked = res.getPayloadValue()["locked"].asBool().unwrapOr(false);
                m_devOnly = res.getPayloadValue()["dev-only"].asBool().unwrapOr(false);

                auto cmmtRes = std::move(res).getPayload<srv::CommentListResponse>();
                if (cmmtRes.isErr()) return fallback(cmmtRes.unwrapErr());

                auto cmmt = std::move(cmmtRes).unwrap();
                m_page = cmmt.pagination.page;
                m_maxPage = cmmt.pagination.totalPages;
                m_maxComments = cmmt.pagination.totalItems;

                setupCommentInterface();

                for (auto& comment : cmmt.items) {
                    auto cell = CommentItem::create(
                        std::move(comment),
                        m_commentList->getScaledContentWidth(),
                        true,
                        m_geodeTheme
                    );
                    cell->setActionCallback([this](CommentAction act, Comment const* cmmt, std::optional<std::string> reason, std::optional<asp::Duration> duration) {
                        switch (act) {
                            default: return;

                            case CommentAction::Delete: return onDelete(cmmt);
                            case CommentAction::Report: return onReport(cmmt);
                            case CommentAction::Ban: return onBan(cmmt, std::move(*reason), *duration);
                        };
                    });

                    m_commentList->m_contentLayer->addChild(cell);
                };

                m_pageNextBtn->setVisible(m_page < m_maxPage);
                m_pagePrevBtn->setVisible(m_page > 1);

                m_pageNextBtn->setEnabled(true);
                m_pagePrevBtn->setEnabled(true);

                m_commentList->m_contentLayer->updateLayout();
                m_commentList->scrollToTop();
            } else {
                m_errLabel->setVisible(true);
            };

            updatePageLabel();

            m_refreshBtn->setVisible(true);

            m_loading->setVisible(false);
        }
    );
}

bool CommentsPopup::init(std::string modId, bool geodeTheme) {
    m_modId = std::move(modId);
    m_geodeTheme = geodeTheme;

    if (!GeodePopup::init(430.0f, 270.0f)) return false;

    setID(fmt::format("popup-{}", modId));

    setCloseButtonSpr(
        CircleButtonSprite::createWithSpriteFrameName(
            "close.png"_gode,
            0.875f,
            m_geodeTheme ? CircleBaseColor::DarkPurple : CircleBaseColor::Green
        ),
        0.825f
    );

    m_geodeLoading = LoadingSpinner::create(20.0f);
    m_mainLayer->addChildAtPosition(m_geodeLoading, Anchor::Top, { 0.0f, -18.75f });

    auto addModNode = [this](CommentModNode* modNode) {
        m_mainLayer->addChildAtPosition(modNode, Anchor::Top, { 0.0f, -8.25f });
        m_geodeLoading->setVisible(false);
    };

    if (Loader::get()->isModInstalled(m_modId)) {
        auto modNode = CommentModNode::create(m_modId);
        addModNode(modNode);
    } else {
        if (auto const it = impl::INDEXED_MODS.find(m_modId); it != impl::INDEXED_MODS.end()) {
            auto modNode = CommentModNode::create(m_modId, it->second);
            addModNode(modNode);
        };

        m_geodeTask.spawn(
            getGeodeData(),
            [this, addModNode = std::move(addModNode)](cw::WebRes res) {
                if (res.isErr()) return log::error("{}: {}", res.getCode(), res.getError());

                auto dataRes = res.getPayload<GeodeMod>();
                if (dataRes.isErr()) return log::error("Failed to serialize response: {}", dataRes.unwrapErr());

                impl::INDEXED_MODS[m_modId] = std::move(dataRes).unwrap();

                auto modNode = CommentModNode::create(m_modId, impl::INDEXED_MODS[m_modId]);
                addModNode(modNode);
            }
        );
    };

    setupCommentInterface();

    static constexpr auto pageBtnSprName = "GJ_arrow_02_001.png";

    m_pageNextBtn = Button::createWithSpriteFrameName(
        pageBtnSprName,
        [this](Button* sender) {
            if (m_page < m_maxPage) m_page++;
            if (m_page > m_maxPage) m_page = m_maxPage;

            sender->setVisible(m_page < m_maxPage);

            refreshComments(true);
        }
    );
    m_pageNextBtn->setID("next-page-btn");
    m_pageNextBtn->setScale(0.875f);
    m_pageNextBtn->setVisible(false);

    if (auto spr = typeinfo_cast<CCSprite*>(m_pageNextBtn->getDisplayNode())) spr->setFlipX(true);

    m_pagePrevBtn = Button::createWithSpriteFrameName(
        pageBtnSprName,
        [this](Button* sender) {
            if (m_page > 1) m_page--;

            sender->setVisible(m_page > 1);

            refreshComments(true);
        }
    );
    m_pagePrevBtn->setID("previous-page-btn");
    m_pagePrevBtn->setScale(0.875f);
    m_pagePrevBtn->setVisible(false);

    m_mainLayer->addChildAtPosition(m_pageNextBtn, Anchor::Right, { -18.75f, -3.75f });
    m_mainLayer->addChildAtPosition(m_pagePrevBtn, Anchor::Left, { 18.75f, -3.75f });

    m_pageLabel = Label::create("Loading...", cw::font::gold);
    m_pageLabel->setID("page-label");
    m_pageLabel->setScale(0.5f);
    m_pageLabel->setAnchorPoint({ 1, 1 });
    m_pageLabel->setAlignment(Label::Alignment::Right);

    m_mainLayer->addChildAtPosition(m_pageLabel, Anchor::BottomRight, { -15.0f, -1.25f });

    auto pageMenuLayout = cw::layout::createColumn(2.5f, true);

    auto pageMenu = CCNode::create();
    pageMenu->setID("page-menu");
    pageMenu->setAnchorPoint({ 0.0f, 1.0f });
    pageMenu->setLayout(pageMenuLayout);

    m_mainLayer->addChildAtPosition(pageMenu, Anchor::TopLeft, { 7.5f, -25.0f });

    m_pageBtnLabel = Label::create(cw::fmtNum(m_page), cw::font::big);
    m_pageBtnLabel->setAlignment(Label::Alignment::Center);

    auto pageBtnSprite = EditorButtonSprite::create(
        m_pageBtnLabel,
        geodeTheme ? EditorBaseColor::Gray : EditorBaseColor::LightBlue
    );

    m_pageBtnLabel->setLimitLabelWidth(pageBtnSprite->getContentWidth() - 2.5f, 0.675f);

    auto pageBtn = Button::createWithNode(
        pageBtnSprite,
        [this, geodeTheme](auto) {
            if (m_maxPage <= 1) return Notification::create("No pages to jump to", NotificationIcon::Info)->show();

            auto popup = cw::NumberInputPopup::create(
                m_page,
                "Jump to Page",
                geodeTheme ? "GE_square01.png"_gode : "GJ_square01.png",
                1.0,
                m_maxPage
            );
            popup->setCloseButtonColor(geodeTheme ? CircleBaseColor::DarkPurple : CircleBaseColor::Green);
            popup->setupSubmitBtn("Go", geodeTheme ? "GE_button_05.png"_gode : "GJ_button_01.png");
            popup->enableSlider(true);

            popup->setSubmitCallback([this](cw::NumberInputPopup* sender, double page) {
                m_page = page;
                refreshComments(true);

                sender->removeFromParent();
            });

            popup->show();
        }
    );
    pageBtn->setID("jump-to-page-btn");
    pageBtn->setScale(0.75f);

    auto sortToggle = Toggler::create(
        EditorButtonSprite::createWithSpriteFrameName(
            "particle_48_001.png",
            0.675f,
            geodeTheme ? EditorBaseColor::DarkGray : EditorBaseColor::Green
        ),
        EditorButtonSprite::createWithSpriteFrameName(
            "particle_197_001.png",
            0.675f,
            geodeTheme ? EditorBaseColor::DarkGray : EditorBaseColor::Green
        ),
        [this](auto, bool toggled) {
            m_sortBy = toggled ? SortOption::Recent : SortOption::Likes;
            refreshComments(true);
        }
    );
    sortToggle->setID("toggle-sorting-btn");
    sortToggle->setToggled(true);
    sortToggle->setScale(0.75f);

    pageMenu->addChild(pageBtn);
    pageMenu->addChild(sortToggle);

    // dealing with macros and multiple build types just for owner only would be annoying
    if (GJAccountManager::sharedState()->m_accountID == CW_OWNER) {
        auto lockBtn = Button::createWithNode(
            EditorButtonSprite::createWithSpriteFrameName(
                "particle_194_001.png",
                0.675f,
                geodeTheme ? EditorBaseColor::DarkGray : EditorBaseColor::Green
            ),
            [this](auto) {
                if (m_lockTask.isPending() || m_commentTask.isPending()) return;

                m_lockTask.spawn(
                    lockComments(!m_locked),
                    [this](cw::WebRes res) {
                        if (res.isOk()) return refreshComments(true);
                    }
                );
            }
        );
        lockBtn->setID("lock-thread-btn");
        lockBtn->setScale(0.75f);

        pageMenu->addChild(lockBtn);
    };

    pageMenu->updateLayout();

    auto linkBtnMenuLayout = cw::layout::createColumn(1.75f);

    auto linkBtnMenu = CCNode::create();
    linkBtnMenu->setID("link-container");
    linkBtnMenu->setContentSize({ 12.5f, 1.25f });
    linkBtnMenu->setZOrder(1);
    linkBtnMenu->setLayout(linkBtnMenuLayout);

    m_mainLayer->addChildAtPosition(linkBtnMenu, Anchor::BottomLeft, { 7.5f, 7.5f });

    auto linkBtns = std::array{
        cw::LinkButton{
            "settings-btn",
            "accountBtn_settings_001.png",
            [](auto) {
                openSettingsPopup(Mod::get());
            },
        },
        cw::LinkButton{
            "comment-rules-btn",
            "accountBtn_myLists_001.png",
            [](auto) {
                popups::showRules();
            },
        },
        cw::LinkButton{
            "discord-btn",
            "gj_discordIcon_001.png",
            [](auto) {
                cw::popups::showDiscord();
            },
        },
    };

    for (auto& linkBtn : linkBtns) {
        auto b = Button::createWithSpriteFrameName(
            linkBtn.sprite,
            std::move(linkBtn.callback)
        );
        b->setID(std::move(linkBtn.id));

        cue::rescaleToMatch(b, 22.5f);

        linkBtnMenu->addChild(b);
    };

    linkBtnMenu->updateLayout();

    m_refreshBtn = Button::createWithNode(
        CircleButtonSprite::createWithSpriteFrameName(
            "reload.png"_gode,
            0.975f,
            m_geodeTheme ? CircleBaseColor::DarkPurple : CircleBaseColor::Green
        ),
        [this](Button* sender) {
            refreshComments();
        }
    );
    m_refreshBtn->setID("refresh-comments-btn");
    m_refreshBtn->setScale(0.625f);

    m_mainLayer->addChildAtPosition(m_refreshBtn, Anchor::BottomRight, {}, false);

    cw::addHelpButton(
        m_mainLayer,
        "This is the <cg>Mod Comment Menu</c>. You can <cy>read and send comments about this mod</c> here. Remember to <cr>read and follow the rules</c>."
    );

    refreshComments();

    return true;
}

void CommentsPopup::onSend(Button* sender) {
    if (!impl::isStaff() && !showInput()) return;

    m_inputBox->unfocus();

    auto elapsed = s_lastComment.elapsed().seconds();
    if (elapsed < impl::COMMENT_WAIT) {
        auto remaining = impl::COMMENT_WAIT - elapsed;

        cw::showAlert(
            "Slow Down!",
            fmt::format("You must <co>wait {} {} before sending your next comment</c>!", remaining, str::plurals::appendS("second", remaining)),
            "OK",
            nullptr,
            nullptr
        );

        return;
    };

    auto inputStr = str::trim(m_inputBox->getString());

    if (inputStr.size() > impl::MAX_COMMENT_CHARS) return Notification::create(fmt::format("Comment exceeds {} characters", impl::MAX_COMMENT_CHARS), NotificationIcon::Warning)->show();
    if (inputStr.empty()) return Notification::create("Comment cannot be empty.", NotificationIcon::Error)->show();

    sender->setEnabled(false);
    if (auto spr = typeinfo_cast<CCSprite*>(sender->getDisplayNode())) spr->setColor({ 65, 65, 65 });

    m_refreshBtn->setVisible(false);

    m_commentTask.spawn(
        sendComment(std::move(inputStr)),
        [this, sender](cw::WebRes res) {
            if (res.isOk()) {
                s_lastComment = asp::Instant::now();

                m_page = 1;
                m_inputBox->setString("", true);

                refreshComments();
            } else if (res.isErr()) {
                m_refreshBtn->setVisible(true);
                Notification::create(fmt::format("Error {}", res.getCode()), NotificationIcon::Error)->show();
            };

            if (auto spr = typeinfo_cast<CCSprite*>(sender->getDisplayNode())) spr->setColor({ 255, 255, 255 });
            sender->setEnabled(true);
        }
    );
}

void CommentsPopup::onDelete(Comment const* cmmt) {
    if (m_commentActionTask.isPending()) return;

    cw::showAlert(
        "Delete Comment",
        "<cr>Delete</c> this comment?",
        "Cancel",
        "Yes",
        [this, cmmt](auto, bool ok) {
            if (ok) m_commentActionTask.spawn(
                deleteComment(cmmt->id),
                [this](cw::WebRes res) {
                    if (res.isOk()) return refreshComments(true);
                    Notification::create(fmt::format("Failed to delete comment ({})", res.getCode()), NotificationIcon::Error)->show();
                }
            );
        }
    );
}

void CommentsPopup::onReport(Comment const* cmmt) {
    if (m_commentActionTask.isPending()) return;

    if (SelfDirector::get()->isReported(cmmt->id)) return Notification::create("You already reported this comment", NotificationIcon::Warning)->show();

    CommentReportPopup::create(
        cmmt,
        [this](Comment const* cmmt, std::string reason) {
            if (auto popup = CCScene::get()->getChildByType<CommentReportPopup>()) cue::resetNode(popup);
            auto popup = ProcessPopup::create("Sending report...");
            popup->show();

            popup->setCloseCallback([this](ProcessPopup* sender, ProcessPopup::State state) {
                if (state == ProcessPopup::State::Ongoing) {
                    m_commentActionTask.cancel();
                    Notification::create("Canceled report", NotificationIcon::Error)->show();
                };

                sender->removeFromParent();
            });

            m_commentActionTask.spawn(
                reportComment(cmmt->id, std::move(reason)),
                [cmmt, popup = Ref(popup)](cw::WebRes res) {
                    if (res.isErr()) return popup->setFailure(fmt::format("Failed to report comment ({})", res.getCode()));

                    SelfDirector::get()->setReport(cmmt->id);
                    popup->setSuccess("Reported successfully");
                }
            );
        },
        m_geodeTheme
    )
        ->show();
}

void CommentsPopup::onBan(Comment const* cmmt, std::string reason, asp::Duration duration) {
    auto popup = ProcessPopup::create("Requesting ban...");
    popup->show();

    popup->setCloseCallback([this](ProcessPopup* sender, ProcessPopup::State state) {
        if (state == ProcessPopup::State::Ongoing) {
            m_commentActionTask.cancel();
            Notification::create("Ban canceled", NotificationIcon::Error)->show();
        };

        if (state == ProcessPopup::State::Success) refreshComments();

        sender->removeFromParent();
    });

    m_commentActionTask.spawn(
        banCommentUser(cmmt->author.id, std::move(reason), duration),
        [cmmt, popup = Ref(popup)](cw::WebRes res) {
            if (res.isErr()) return popup->setFailure(fmt::format("Failed to ban user ({})", res.getCode()));

            SelfDirector::get()->setReport(cmmt->id);
            popup->setSuccess("Banned successfully");
        }
    );
}

void CommentsPopup::onExit() {
    if (auto popup = CCScene::get()->getChildByType<RulesPopup>()) popup->removeFromParent();

    s_lastComment = asp::Instant();
    s_lastRefresh = asp::Instant();

    GeodePopup::onExit();
}

CommentsPopup* CommentsPopup::create(std::string modId, bool geodeTheme) {
    auto ret = new CommentsPopup();
    if (ret->init(std::move(modId), geodeTheme)) {
        ret->autorelease();
        return ret;
    };

    delete ret;
    return nullptr;
}