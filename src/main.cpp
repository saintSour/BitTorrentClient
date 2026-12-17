#include "bencode.hpp"

#include <boost/asio.hpp>

#include <iostream>
#include <fstream>

int main(int argc, char** argv) {
    try {
        // std::string sample = "d4:infod6:lengthi123456e4:name8:test.isoe8:announce19:http://tracker.teste";
        // auto root = bencode::decode(sample);
        
        // const auto& dict = root.as<bencode::Dict>();
        // std::cout << "Announce: " << dict.at("announce").as<bencode::String>() << "\n";
        // std::cout << "Raw info bytes: " << dict.at("info").raw_data << "\n";

        std::ifstream file("../big-buck-bunny.torrent", std::ios::binary);
        std::stringstream buffer;
        buffer << file.rdbuf();
        auto torrent_root = bencode::decode(buffer.str());
        std::cout << "Torrent parsed successfully! Announce: " 
                  << torrent_root.as<bencode::Dict>().at("announce").as<bencode::String>() << "\n";
        std::cout << torrent_root.as<bencode::Dict>().at("info").as<bencode::Dict>().at("name").as<bencode::String>();
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }
    return 0;
}