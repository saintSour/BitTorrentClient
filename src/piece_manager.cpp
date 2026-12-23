#include "piece_manager.hpp"

namespace torrent {

    std::optional<size_t> PieceManager::pick_piece(const PeerSession& session) {
        for (size_t i = 0; i < states.size(); i++) {
            if (states[i] == PieceState::MISSING && session.has_piece(i)) {
                states[i] = PieceState::INPROGRESS;
                return i;
            }
        }
        
        return std::nullopt;
    }

    void PieceManager::mark_downloaded(size_t index) {
        if (index >= states.size()) {
            throw std::out_of_range("Index state out of range");
        }

        if (states[index] != PieceState::DOWNLOADED) {
            states[index] = PieceState::DOWNLOADED;
            downloaded_count++;
        }
    }

    void PieceManager::mark_failed(size_t index) {
        if (index >= states.size()) {
            throw std::out_of_range("Index state out of range");
        }

        if (states[index] == PieceState::INPROGRESS) {
            states[index] = PieceState::MISSING;
        }
    }

    bool PieceManager::is_complete() const {
        return downloaded_count == states.size();
    }

} // namespace torrent