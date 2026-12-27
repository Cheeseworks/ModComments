#pragma once

#include <util/Macros.h>

#include <ui/CommentsPopup.hpp>

#include <util/Comments.hpp>
#include <util/GeodeMod.hpp>

#include <rhatt/util/strings.hpp>

#include <Geode/Geode.hpp>

#include <Geode/ui/Style.hpp>

namespace cw::modcmmts {
    enum class CommentUserStatus : uint8_t {
        Owner,
        Staff,
        ModDev,
        VerifiedDev,
        IndexStaff,
        LeadDev,
    };

    namespace ui {
        class CommentReportPopup final : public geode::GeodePopup, private base::InputLimiter {
            using Callback = geode::Function<void(Comment const*, std::string)>;

        private:
            Callback m_callback = nullptr;

        protected:
            bool init(Comment const* cmmt, Callback&& cb, bool geodeTheme);

        public:
            static CommentReportPopup* create(Comment const* cmmt, Callback&& cb, bool geodeTheme = false);
        };

        class CommentItem final : public cocos2d::CCNode {
            using Callback = geode::Function<void(CommentAction, Comment const*, std::optional<std::string>, std::optional<asp::Duration>)>;

        private:
            Comment m_comment;
            Callback m_callback = nullptr;

            cocos2d::CCNode* m_userMenu = nullptr;
            geode::Label* m_contentLabel = nullptr;

            cocos2d::CCNode* m_actionMenu = nullptr;

            geode::Button* m_likeBtn = nullptr;
            geode::Button* m_dislikeBtn = nullptr;

            geode::Ref<geode::Label> m_likeLabel = nullptr;
            geode::Ref<geode::Label> m_dislikeLabel = nullptr;

            geode::async::TaskHolder<WebRes> m_voteTask;

            arc::Future<WebRes> sendVote(CommentVote vote);

            void addBadge(CommentUserStatus type);
            void addBadge(DevLevel type);

            void addVoteNodes(cocos2d::CCNode* to, geode::Button*& btn, geode::Ref<geode::Label>& label, CommentVote type);

            geode::Button* createActionButton(CommentAction type, bool geodeTheme = false);

        protected:
            void voteCallback(CommentVote t);

            bool isSelf() const noexcept;

            bool init(Comment cmmt, float width, bool buttons, bool geodeTheme);

        public:
            static CommentItem* create(Comment cmmt, float width, bool buttons = true, bool geodeTheme = false);

            void setActionCallback(Callback&& cb);

            Comment const* getComment() const noexcept;
        };
    };
};

#define CW_DEVBADGES_MOD "hiimjustin000.developer_badges"

template <geode::utils::string::ConstexprString Lit>
constexpr auto operator""_devBadges() {
    return cw::str::internal::join<CW_DEVBADGES_MOD "/", '\0', Lit>();
}