#pragma once

#include "Comments.hpp"

#include "Macros.h"

#include <rhatt/base/Singleton.hpp>

namespace cw::modcmmts {
    class SelfDirector final : public ::cw::base::Singleton<SelfDirector>, public UploadPopupDelegate {
    private:
        std::optional<CommentUser> m_user = std::nullopt;
        std::optional<CommentBannedUser> m_banData = std::nullopt;

        geode::Ref<geode::ProcessPopup> m_authProgPopup = nullptr;

        geode::async::TaskHolder<WebRes> m_authTask;

        std::unordered_set<uint64_t> m_reportedAds;

    public:
        void startAuth();

        arc::Future<WebRes> authorize();

        void setCurrentUser(CommentUser user);
        void setReport(uint64_t id, bool unset = false);

        geode::Result<const CommentUser> getCurrentUser() const noexcept;
        geode::Result<const CommentBannedUser> getBanData() const noexcept;

        bool isAuthorized() const noexcept;
        bool isBanned() const noexcept;
        bool isStaff() const noexcept;
        bool isDev() const noexcept;

        bool isReported(uint64_t id) const noexcept;
    };

    namespace players {
        UserIcons getUserIcons();
        arc::Future<UserIcons> getUserIconsCo();
    };
};