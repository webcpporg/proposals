#include <cstddef>
#include <iostream>
#include <iterator>
#include <string>

#include <libtorrent/bdecode.hpp>
#include <libtorrent/bencode.hpp>
#include <libtorrent/entry.hpp>

int main()
{
    namespace lt = libtorrent;
    std::cout << "token_bytes=" << sizeof(lt::aux::bdecode_token) << '\n';
    for (std::string input; std::getline(std::cin, input);)
    {
        lt::error_code ec;
        int position = -1;
        auto root = lt::bdecode({input.data(), std::ssize(input)}, ec, &position);
        std::cout << input << '\t';
        if (ec)
        {
            std::cout << ec.message() << " at " << position << '\n';
            continue;
        }

        char message[150]{};
        bool soft = root.has_soft_error(message);
        std::cout << (soft ? message : "ok") << " bytes=" << root.data_section().size();
        if (root.type() == root.dict_t)
        {
            std::cout << " pairs=" << root.dict_size();
            if (auto a = root.dict_find_int("a"))
                std::cout << " a=" << a.int_value();
            if (auto info = root.dict_find("info"))
            {
                auto bytes = info.data_section();
                std::cout << " info@" << info.data_offset() << '+' << bytes.size()
                          << '=' << std::string(bytes.begin(), bytes.end());
            }
        }
        if (root.type() == root.int_t)
            std::cout << " int=" << root.int_value();
        std::string encoded;
        lt::bencode(std::back_inserter(encoded), lt::entry{root});
        std::cout << " encoded=" << encoded << '\n';
    }
}
