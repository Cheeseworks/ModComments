#include "../CommentUI.hpp"

#include <cw.h>

#include <rhatt/prelude.h>

#include <cue/PlayerIcon.hpp>

#include <Geode/Geode.hpp>

#include <Geode/utils/ColorProvider.hpp>

using namespace geode::prelude;
using namespace cw::modcmmts;

namespace cw::modcmmts {
    struct CommentUserStatusData final {
        std::string name;
        std::string description;
        std::string badgeSprite;
    };

    namespace impl {
        static constexpr uint8_t MAX_REPORT_CHARS = 48;

        static bool isStaff() {
            auto userRes = SelfDirector::get()->getCurrentUser();
            if (userRes.isErr()) return false;

            auto staff = userRes.unwrap().staff;
#ifdef CW_TESTING
            log::trace("Current user {} staff", staff ? "is" : "is NOT");
#endif

            return staff;
        }

        static CommentUserStatusData const& getDataForStatus(CommentUserStatus status) noexcept {
            static CommentUserStatusData const owner{
                "Mod Comments Owner",
                "is the <cg>Mod Comments owner</c>. They own and actively develop this mod.",
                "badge_owner.png"_spr,
            };

            static CommentUserStatusData const staff{
                "Mod Comments Staff",
                "is a <cg>Comment moderator</c>. They oversee comment sections and review user reports to keep conversations safe for everyone.",
                "badge_staff.png"_spr,
            };

            static CommentUserStatusData const modDev{
                "Mod Developer",
                "is a Geode <ca>Mod Developer</c>, they develop mods for the <cs>Geode mods index</c>.",
                "badge01.png"_devBadges,
            };

            static CommentUserStatusData const verifiedDev{
                "Verified Developer",
                "is a Geode <cd>Verified Mod Developer</c>, they develop mods for the <cs>Geode mods index</c>.",
                "badge02.png"_devBadges,
            };

            static CommentUserStatusData const indexStaff{
                "Index Staff",
                "is a Geode <co>Index Staff member</c>, they are responsible for reviewing and moderating mods on the <cs>Geode mods index</c>.",
                "badge03.png"_devBadges,
            };

            static CommentUserStatusData const leadDev{
                "Lead Developer",
                "is a Geode <cy>Lead Developer</c>, they actively maintain crucial parts of the <cs>Geode SDK</c> framework and/or index.",
                "badge04.png"_devBadges,
            };

            switch (status) {
                default: [[fallthrough]];

                case CommentUserStatus::Staff: return staff;
                case CommentUserStatus::Owner: return owner;

                case CommentUserStatus::ModDev: return modDev;
                case CommentUserStatus::VerifiedDev: return verifiedDev;
                case CommentUserStatus::IndexStaff: return indexStaff;
                case CommentUserStatus::LeadDev: return leadDev;
            }
        }

        static bool isDevBadges() {
            static auto loaded = Loader::get()->isModInstalled(CW_DEVBADGES_MOD);
            return loaded;
        }
    };
};

bool CommentReportPopup::init(Comment const* cmmt, Callback&& cb, bool geodeTheme) {
    m_callback = std::move(cb);

    if (!GeodePopup::init(300.0f, 185.0f)) return false;

    setID("report-popup"_spr);
    setTitle(fmt::format("Report {}", cmmt->author.username));

    setCloseButtonSpr(
        CircleButtonSprite::createWithSpriteFrameName(
            "close.png"_gode,
            0.875f,
            geodeTheme ? CircleBaseColor::DarkPurple : CircleBaseColor::Green
        ),
        0.825f
    );

    auto cell = CommentItem::create(*cmmt, m_mainLayer->getContentWidth() * 0.925f, false, geodeTheme);
    cell->setID("comment-cell");

    m_mainLayer->addChildAtPosition(cell, Anchor::Center, { 0.0f, -15.0f });

    auto label = Label::createRich("If you believe this user's comment <cr>breaks our rules</c>, <cy>describe why using the text box below</c>. Thank you!", cw::ui::font::chat);
    label->setScale(0.675f);
    label->setAnchorPoint({ 0.5, 1 });
    label->setAlignment(Label::Alignment::Center);
    label->setMaxWidth((m_mainLayer->getContentWidth() - 37.5f) * 1.425f);

    m_mainLayer->addChildAtPosition(label, Anchor::Top, { 0.0f, -32.5f });

    m_inputBox = TextInput::create(m_mainLayer->getContentWidth() - 25.0f, "Tell us about this comment...", cw::ui::font::chat);
    m_inputBox->setID("description-input");
    m_inputBox->setMaxCharCount(impl::MAX_REPORT_CHARS);
    m_inputBox->setContentHeight(m_inputBox->getScaledContentHeight() * 1.5f);

    createInputLimitLabel(impl::MAX_REPORT_CHARS);

    setMildLimitWarning(34);
    setModerateLimitWarning(42);

    m_mainLayer->addChildAtPosition(m_inputBox, Anchor::Center, { 0.0f, -37.5f });

    auto warning = Label::createRich("<co>False reports</c> will most likely result in <cr>action taken on your own account</c>, please be mindful of the reports you send!", cw::ui::font::chat);
    warning->setScale(0.5f);
    warning->setAnchorPoint({ 0.5, 1 });
    warning->setAlignment(Label::Alignment::Center);
    warning->setMaxWidth((m_mainLayer->getContentWidth() - 32.5f) * 1.75f);

    m_mainLayer->addChildAtPosition(warning, Anchor::Center, { 0.0f, -57.5f });

    auto sendBtn = Button::createWithNode(
        ButtonSprite::create(
            "Submit",
            cw::ui::font::gold,
            geodeTheme ? "GE_button_05.png"_gode : "GJ_button_01.png",
            0.875f
        ),
        [this, &cmmt](Button* sender) {
            auto inputStr = str::trim(m_inputBox->getString());

            if (inputStr.size() > impl::MAX_REPORT_CHARS) return Notification::create(fmt::format("Comment exceeds {} characters", impl::MAX_REPORT_CHARS), NotificationIcon::Warning)->show();
            if (inputStr.empty()) return Notification::create("Report cannot be empty.", NotificationIcon::Error)->show();

            m_callback(cmmt, std::move(inputStr));
        }
    );
    sendBtn->setID("submit-idea-btn");
    sendBtn->setScale(0.75f);

    m_mainLayer->addChildAtPosition(sendBtn, Anchor::Bottom);

    popups::addRulesBtn(m_mainLayer);

    return true;
}

CommentReportPopup* CommentReportPopup::create(Comment const* cmmt, Callback&& cb, bool geodeTheme) {
    auto ret = new CommentReportPopup();
    if (ret->init(cmmt, std::move(cb), geodeTheme)) {
        ret->autorelease();
        return ret;
    };

    delete ret;
    return nullptr;
}

void CommentItem::addBadge(CommentUserStatus type) {
    auto const& info = impl::getDataForStatus(type);

    auto btn = Button::createWithSpriteFrameName(
        info.badgeSprite,
        [this, &info](auto) {
            cw::showAlert(
                info.name.c_str(),
                fmt::format("<cc>{}</c> {}", m_comment.author.username, info.description),
                "OK",
                nullptr,
                nullptr
            );
        }
    );
    btn->setID("badge-info-btn");
    btn->setScaleMultiplier(1.125f);

    cue::rescaleToMatch(btn, 12.5f);

    m_userMenu->addChild(btn);
}

void CommentItem::addBadge(DevLevel type) {
    switch (type) {
        default: return;

        case DevLevel::Mod: return addBadge(CommentUserStatus::ModDev);
        case DevLevel::Verified: return addBadge(CommentUserStatus::VerifiedDev);
        case DevLevel::Staff: return addBadge(CommentUserStatus::IndexStaff);
        case DevLevel::Lead: return addBadge(CommentUserStatus::LeadDev);
    }
}

void CommentItem::addVoteNodes(CCNode* to, Button*& btn, Ref<Label>& label, CommentVote type) {
    auto like = type == CommentVote::Like;

    label = Label::create(fmt::format("{}", like ? m_comment.likes : m_comment.dislikes), cw::ui::font::big);
    label->setScale(0.375f);

    to->addChild(label);

    btn = Button::createWithSpriteFrameName(
        like ? "GJ_likesIcon_001.png" : "GJ_dislikesIcon_001.png",
        [this, type](auto) {
#ifdef CW_TESTING
            log::debug("current vote is {}", m_comment.myVote);
#endif
            if (m_comment.myVote.has_value()) voteCallback((*m_comment.myVote == (int8_t)type) ? CommentVote::None : type);
        }
    );
    btn->setID(like ? "like-btn" : "dislike-btn");
    btn->setScale(0.625f);

    to->addChild(btn);

    btn->setEnabled(argon::signedIn());

    to->updateLayout();
}

arc::Future<cw::WebRes> CommentItem::sendVote(CommentVote vote) {
    CW_ARGON_UNWRAP(auto token);

    matjson::Value body;
    body["comment"] = m_comment.id;
    body["vote"] = (int8_t)vote;

    auto req = (co_await request::withAuthCo(std::move(token)))
                   .bodyJSON(body);

    co_return cw::request::parse(co_await req.put("/v2/comments/vote"_api));
}

bool CommentItem::init(Comment cmmt, float width, bool buttons, bool geodeTheme) {
    m_comment = std::move(cmmt);

    if (!CCNode::init()) return false;

    setAnchorPoint({ 0.5, 0 });
    setContentSize({ width, 47.5f });

    auto bg = cue::createBackground(
        getScaledContentSize(),
        {
            .opacity = (uint8_t)(isSelf() ? 125 : 100),
            .texture = "white-square.png"_gode,
            .zOrder = -1,
            .id = "",
        }
    );
    bg->setColor(
        ColorProvider::get()->color3b(
            isSelf()  // :3c
                ?
                geodeTheme ? "mod-developer-item-bg"_gode : "mod-list-tab-selected-bg"_gode :
                geodeTheme ? "mod-list-tab-selected-bg"_gode : "mod-developer-item-bg"_gode
        )
    );

    addChildAtPosition(bg, Anchor::Center);

    auto userMenuLayout = cw::layout::createRow()
                              ->setMainAxisAlignment(MainAxisAlignment::Start);

    m_userMenu = CCNode::create();
    m_userMenu->setID("username-container");
    m_userMenu->setAnchorPoint({ 0, 1 });
    m_userMenu->setLayout(userMenuLayout);

    addChildAtPosition(m_userMenu, Anchor::TopLeft, { 5.0f, -5.0f });

    auto& user = m_comment.author;

    auto icon = cue::PlayerIcon::create(user.iconType, user.icon, user.color1, user.color2, user.useGlow ? user.colorGlow : -1);
    icon->setID("player-icon");

    cue::rescaleToMatch(icon, 15.0f);

    m_userMenu->addChild(icon);

    auto username = cw::createProfileBtn(user.username, user.id, cw::ui::font::gold);
    username->setID("view-player-profile-btn");
    username->setScale(0.625f);
    username->setScaleMultiplier(1.125f);

    m_userMenu->addChild(username);

    if (m_comment.author.id == CW_OWNER) {
        addBadge(CommentUserStatus::Owner);
    } else if (m_comment.author.staff) {
        addBadge(CommentUserStatus::Staff);
    } else if (impl::isDevBadges()) {
        if (m_comment.author.dev.has_value()) addBadge(*m_comment.author.dev);
    };

    if (argon::signedIn() && !isSelf() && cw::str::contains(m_comment.content, fmt::format("@{}", GJAccountManager::get()->m_username))) {
        auto mentionLabel = Label::create("mentioned you", cw::ui::font::geode::bold);
        mentionLabel->setID("mention-label");
        mentionLabel->setScale(0.425f);
        mentionLabel->setOpacity(200);
        mentionLabel->setAlignment(Label::Alignment::Left);

        m_userMenu->addChild(mentionLabel);

        bg->setColor(cw::colors::teal);
    };

    m_userMenu->updateLayout();

    m_contentLabel = Label::create(m_comment.content, cw::ui::font::geode::regular);
    m_contentLabel->setID("comment-content-label");
    m_contentLabel->setScale(0.5f);
    m_contentLabel->setAnchorPoint({ 0, 1 });
    m_contentLabel->setBreakWords(true);

    buttons ? m_contentLabel->setMaxWidth(getScaledContentWidth() * 1.375f)  // <- cuts off way too early for some reason
              :
              m_contentLabel->setLimitLabelWidth(getScaledContentWidth() - 32.5f, 0.5f);

    m_contentLabel->setAlignment(Label::Alignment::Left);

    addChildAtPosition(m_contentLabel, Anchor::TopLeft, { 27.5f, -25.0f });

    setContentHeight(getScaledContentHeight() + m_contentLabel->getScaledContentHeight() - 12.5f);
    bg->setContentSize(getScaledContentSize());

    updateLayout();

    if (buttons) {
        auto actionMenuLayout = cw::layout::createRow(2.5f, true)
                                    ->setMainAxisAlignment(MainAxisAlignment::End);

        m_actionMenu = CCNode::create();
        m_actionMenu->setID("action-container");
        m_actionMenu->setAnchorPoint({ 1, 1 });
        m_actionMenu->setLayout(actionMenuLayout);

        addChildAtPosition(m_actionMenu, Anchor::TopRight, { -3.75f, -3.75f });

        if (argon::signedIn()) {
            Button* actionBtn = nullptr;

            if (impl::isStaff() && !m_comment.author.staff && !isSelf()) {
                actionBtn = Button::createWithNode(
                    CircleButtonSprite::createWithSpriteFrameName(
                        "GJ_hammerIcon_001.png",
                        0.95f,
                        geodeTheme ? CircleBaseColor::DarkPurple : CircleBaseColor::Green
                    ),
                    [this](auto) {
                        StaffPopup::create(
                            &m_comment,
                            [this](CommentAction action, Comment const* cmmt, std::optional<std::string> reason, std::optional<asp::Duration> duration) {
                                m_callback(action, cmmt, std::move(reason), duration);
                            }
                        )->show();
                    }
                );
                actionBtn->setID("staff-panel-btn");
            } else if (isSelf()) {
                actionBtn = Button::createWithSpriteFrameName(
                    "GJ_trashBtn_001.png",
                    [this](auto) {
                        m_callback(CommentAction::Delete, &m_comment, std::nullopt, std::nullopt);
                    }
                );
                actionBtn->setID("delete-comment-btn");
            } else {
                actionBtn = Button::createWithNode(
                    CircleButtonSprite::createWithSpriteFrameName(
                        "exclamation-red.png"_gode,
                        0.875f,
                        geodeTheme ? CircleBaseColor::DarkPurple : CircleBaseColor::Green
                    ),
                    [this](auto) {
                        m_callback(CommentAction::Report, &m_comment, std::nullopt, std::nullopt);
                    }
                );
                actionBtn->setID("report-comment-btn");
            };
            actionBtn->setScale(0.925f);

            cue::rescaleToMatch(actionBtn, 20.0f);

            m_actionMenu->addChild(actionBtn);
        };

        addVoteNodes(m_actionMenu, m_dislikeBtn, m_dislikeLabel, CommentVote::Dislike);
        addVoteNodes(m_actionMenu, m_likeBtn, m_likeLabel, CommentVote::Like);
    };

    auto const timePosted = m_comment.created.elapsed();
    std::string timeTxt = (timePosted.seconds() < 3) ? "Just now" : fmt::format("{} ago", timePosted.toHumanString());

    auto time = Label::create(std::move(timeTxt), cw::ui::font::chat);
    time->setID("date-created-label");
    time->setScale(0.5f);
    time->setAnchorPoint({ 1, 0 });
    time->setAlignment(Label::Alignment::Right);
    time->setColor({ 200, 200, 200 });
    time->setOpacity(200);

    addChildAtPosition(time, Anchor::BottomRight, { -5.0f, 5.0f });

    return true;
}

void CommentItem::voteCallback(CommentVote type) {
    auto like = (type == CommentVote::Like);

    if (!m_comment.myVote.has_value()) return;
    auto prevVote = *m_comment.myVote;

    if (prevVote == (like ? 1 : -1)) type = CommentVote::None;

    auto prevLikes = m_comment.likes;
    auto prevDislikes = m_comment.dislikes;

    switch (type) {
        case CommentVote::Like: {
            if (prevVote == 1) {
                if (prevLikes > 0) prevLikes--;
            } else {
                if (prevVote == -1 && prevDislikes > 0) prevDislikes--;
                prevLikes++;
            };
        } break;

        case CommentVote::Dislike: {
            if (prevVote == -1) {
                if (prevDislikes > 0) prevDislikes--;
            } else {
                if (prevVote == 1 && prevLikes > 0) prevLikes--;
                prevDislikes++;
            };
        } break;

        case CommentVote::None: {
            if (prevVote == 1 && prevLikes > 0) {
                prevLikes--;
            } else if (prevVote == -1 && prevDislikes > 0) {
                prevDislikes--;
            };
        } break;
    };

    m_likeLabel->setText(numToAbbreviatedString(prevLikes));
    m_dislikeLabel->setText(numToAbbreviatedString(prevDislikes));

    m_likeBtn->setEnabled(false);
    m_dislikeBtn->setEnabled(false);

    m_actionMenu->updateLayout();

    m_voteTask.spawn(
        sendVote(type),
        [this, prevLikes, prevDislikes, prevVote, like](cw::WebRes res) {
            auto const completed = [this]() {
                m_likeLabel->setText(numToAbbreviatedString(m_comment.likes));
                m_dislikeLabel->setText(numToAbbreviatedString(m_comment.dislikes));

                m_likeBtn->setEnabled(true);
                m_dislikeBtn->setEnabled(true);

                m_actionMenu->updateLayout();
            };

            auto const fallback = [&completed, res](std::string_view err) {
                log::error("{}: {}", res.getCode(), err);
                completed();
            };

            if (res.isErr()) return fallback(res.getError());

            auto cmmtRes = res.getPayload<Comment>();
            if (cmmtRes.isErr()) return fallback(cmmtRes.unwrapErr());

            auto cmmt = std::move(cmmtRes).unwrap();
#ifdef CW_TESTING
            log::debug("setting current voted status to {}({}/{})", *cmmt.myVote, cmmt.likes, cmmt.dislikes);
#endif

            m_comment = std::move(cmmt);

            completed();
        }
    );
}

bool CommentItem::isSelf() const noexcept {
    return GJAccountManager::sharedState()->m_accountID == m_comment.author.id;
}

void CommentItem::setActionCallback(Callback&& cb) {
    m_callback = std::move(cb);
}

Comment const* CommentItem::getComment() const noexcept {
    return &m_comment;
}

CommentItem* CommentItem::create(Comment cmmt, float width, bool buttons, bool geodeTheme) {
    auto ret = new CommentItem();
    if (ret->init(std::move(cmmt), width, buttons, geodeTheme)) {
        ret->autorelease();
        return ret;
    };

    delete ret;
    return nullptr;
}