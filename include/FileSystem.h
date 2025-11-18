#ifndef FILE_SYSTEM_H
#define FILE_SYSTEM_H

#include <stdexcept>
#include "IFileSystem.h"
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

/**
 * RealFileSystem uses the actual std::filesystem.
 */
class RealFileSystem : public IFileSystem {
public:
    bool create_directories(const fs::path& p, std::error_code& ec) override {
        return fs::create_directories(p, ec);
    }

    bool exists(const fs::path& p) const override {
        return fs::exists(p);
    }

    bool remove(const fs::path& p, std::error_code& ec) override {
        return fs::remove(p, ec);
    }

    bool is_regular_file(const fs::path& p, std::error_code& ec) const override {
        return fs::is_regular_file(p, ec);
    }

    std::vector<fs::path> list_directory(const fs::path& p, std::error_code& ec) const override {
        std::vector<fs::path> result;
        for (const auto& entry : fs::directory_iterator(p, ec)) {
            if (ec) return {};
            result.push_back(entry.path());
        }
        return result;
    }

    std::unique_ptr<std::ostream> open_for_write(const fs::path& p) override {
        auto stream = std::make_unique<std::ofstream>();
        // Tell the stream to throw an exception if badbit or failbit is set
        // This can happen if for example, if file system runs out of space
        stream->exceptions(std::ofstream::failbit | std::ofstream::badbit);
        stream->open(p, std::ios::binary);
        if (!stream->good()) {
            return nullptr;
        }
        return stream;
    }

    std::unique_ptr<std::istream> open_for_read(const fs::path& p) const override {
        auto stream = std::make_unique<std::ifstream>(p, std::ios::binary);
        if (!stream->good()) {
            return nullptr;
        }
        return stream;
    }
};

#endif // FILE_SYSTEM_H