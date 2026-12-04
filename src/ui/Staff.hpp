#pragma once

#include "CommentsPopup.hpp"

#include <Geode/Geode.hpp>

#include <Geode/ui/Style.hpp>

namespace cw::modcmmts {
    namespace ui {
        class StaffBanPopup final : public geode::GeodePopup, private base::InputLimiter {
            using Callback = geode::Function<void(std::string, asp::Duration)>;

            enum class DurationType : uint8_t {
                Minute,
                Hour,
                Day,
                Week,
            };

        private:
            CommentUser const* m_user;
            Callback m_callback = nullptr;

            uint64_t m_duration = 10;
            DurationType m_durType = DurationType::Minute;

            asp::Duration getDuration() const;

        protected:
            bool init(CommentUser const* user, Callback&& cb);

        public:
            static StaffBanPopup* create(CommentUser const* user, Callback&& cb);
        };

        class StaffPopup final : public geode::GeodePopup {
            using Callback = geode::Function<void(CommentAction, Comment const*, std::optional<std::string>, std::optional<asp::Duration>)>;

        private:
            Comment const* m_comment;
            Callback m_callback = nullptr;

        protected:
            bool init(Comment const* cmmt, Callback&& cb);

        public:
            static StaffPopup* create(Comment const* cmmt, Callback&& cb);
        };
    };
};