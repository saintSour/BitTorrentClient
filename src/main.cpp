#include "torrent_client.hpp"

#include <boost/program_options.hpp>

#include <iostream>
#include <filesystem>
#include <exception>


int main(int argc, char** argv) {
    namespace po = boost::program_options;

    try {
        torrent::TorrentClient::ClientConfig conf;

        po::options_description desc("Usage: mytorrent [options] <file.torrent>\n\nOptions");
        desc.add_options()
            ("help,h", "Show help message")
            ("torrent,t",po::value<std::filesystem::path>(&conf.torrent_path)->required(), "Path to .torrent file")
            ("output,o",po::value<std::filesystem::path>(&conf.output_dir)->default_value(conf.output_dir), "Download directory")
            ("max-peers,m", po::value<size_t>(&conf.max_peers)->default_value(conf.max_peers), "Max peer connections")
            ("port,p", po::value<uint16_t>(&conf.port)->default_value(conf.port), "Port for incoming data");

        po::positional_options_description pos_desc;
        pos_desc.add("torrent", 1);

        po::variables_map vm;
        po::store(
            po::command_line_parser(argc, argv)
            .options(desc)
            .positional(pos_desc)
            .run(),
            vm
        );

        if (vm.count("help")) {
            std::cout << desc << '\n';
            return 0;
        }

        po::notify(vm);

        uint64_t prev_bytes = 0;
        auto prev_time = std::chrono::steady_clock::now();
        conf.on_progress =
        [&prev_bytes, &prev_time](const torrent::TorrentClient::ProgressStats& stat) {
            auto now = std::chrono::steady_clock::now();
            double dt = std::chrono::duration<double>(now - prev_time).count();
            double speed_mb = (dt > 0.0) ? (static_cast<double>(stat.downloaded_bytes - prev_bytes) / (1024.0 * 1024.0 * dt)) : 0.0;

            constexpr size_t bar_width = 30;
            double ratio = stat.total_bytes > 0
                ? static_cast<double>(stat.downloaded_bytes) / static_cast<double>(stat.total_bytes)
                : 0.0;
            size_t filled = static_cast<size_t>(ratio * bar_width);
            std::string bar;
            bar.reserve(bar_width * 3);
            for (size_t i = 0; i < bar_width; ++i) {
                bar += (i < filled) ? "█" : "░";
            }

            std::cout << "\r[" << bar << "] "
                << std::fixed << std::setprecision(1) << (ratio * 100.0) << "% | "
                << std::setprecision(2) << speed_mb << " MB/s | "
                << "Peers: " << stat.active_peers << "/" << stat.known_peers << " | "
                << "Pieces: " << stat.downloaded_pieces << "/" << stat.total_pieces
                << "\033[K" << std::flush;
        };

        torrent::TorrentClient client(std::move(conf));
        client.run();

        std::cout << "\nDownload finished\n";
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << '\n';
        return 1;
    }
    return 0;
}
