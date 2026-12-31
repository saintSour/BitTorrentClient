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

        torrent::TorrentClient client(std::move(conf));
        client.run();
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << '\n';
        return 1;
    }
    return 0;
}
