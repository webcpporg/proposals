// GCC's umbrella header supplies transitive includes used by this upstream tag.
#include <bits/stdc++.h>
#include <bencode/bencode.hpp>

int main(int argc, char** argv)
{
    if (argc != 3)
        return 2;
    std::string_view input{argv[2]};
    try
    {
        if (std::string_view{argv[1]} == "view")
        {
            auto table = bencode::decode_view(input);
            auto root = table.get_root();
            std::cout << root.bencoded_view();
            if (input.starts_with("d4:info"))
                std::cout << " info=" << root.at("info").bencoded_view();
        }
        else
        {
            auto value = bencode::decode_value(input);
            std::cout << bencode::encode(value);
        }
        std::cout << '\n';
    }
    catch (std::exception const& error)
    {
        std::cout << "caught " << error.what() << '\n';
    }
}
