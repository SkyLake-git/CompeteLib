#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "all"

namespace {
    TEST(UmbrellaAllLocalTest, CoutRedirectsToOutTxt) {
        namespace fs = std::filesystem;
        const fs::path orig_cwd = fs::current_path();
        const fs::path tmp_dir = fs::temp_directory_path() / "competelib_test_all_local";
        fs::remove_all(tmp_dir);
        fs::create_directories(tmp_dir);
        fs::current_path(tmp_dir);

        cout << "hello_local_out" << "\n";
        cout.flush();

        std::ifstream ifs(tmp_dir / "out.txt");
        std::string line;
        std::getline(ifs, line);
        EXPECT_EQ(line, "hello_local_out");

        fs::current_path(orig_cwd);
        fs::remove_all(tmp_dir);
    }
} // namespace
