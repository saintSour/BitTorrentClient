#pragma once

#include "peer_session.hpp"

#include <optional>
#include <vector>
#include <stdexcept>

namespace torrent {

    enum class PieceState {
        MISSING,
        INPROGRESS,
        DOWNLOADED
    };

    class PieceManager {
    private:
        std::vector<PieceState> states;
        size_t downloaded_count = 0;
    
    public:
        explicit PieceManager(size_t total_pieces) : 
            states(total_pieces, PieceState::MISSING),
            downloaded_count(0) {}

        std::optional<size_t> pick_piece(const PeerSession& session);

        void mark_downloaded(size_t index);

        void mark_failed(size_t index);

        bool is_complete() const;
    };

} // namespace torrent