#ifndef FAKE_FILE_SYSTEM_H
#define FAKE_FILE_SYSTEM_H

#include "IFileSystem.h"
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

/**
 * FakeFileSystem simulates a filesystem in memory for testing.
 */
class FakeFileSystem : public IFileSystem {
public:
    // Pre-seed files for test setup
    void add_file(const fs::path& p, const std::string& content) {
        files_[p.string()] = content;
        fs::path parent = p.parent_path();
        while (!parent.empty() && parent.string() != "/") {
            directories_.insert(parent.string());
            parent = parent.parent_path();
        }
    }

    bool create_directories(const fs::path& p, std::error_code& ec) override {
        directories_.insert(p.string());
        ec.clear();
        return true;
    }

    bool exists(const fs::path& p) const override {
        return files_.count(p.string()) || directories_.count(p.string());
    }

    bool remove(const fs::path& p, std::error_code& ec) override {
        if (files_.erase(p.string()) > 0) {
            ec.clear();
            return true;
        }
        ec = std::make_error_code(std::errc::no_such_file_or_directory);
        return false;
    }

    bool is_regular_file(const fs::path& p, std::error_code& ec) const override {
        ec.clear();
        return files_.count(p.string());
    }

    std::vector<fs::path> list_directory(const fs::path& p, std::error_code& ec) const override {
        std::vector<fs::path> result;
        std::string dir_path = p.string();
        for (const auto& pair : files_) {
            fs::path file_path(pair.first);
            if (file_path.parent_path() == dir_path) {
                result.push_back(file_path);
            }
        }
        ec.clear();
        return result;
    }

    // This custom stringstream captures its content into the FakeFileSystem upon destruction.
    class CapturingStringStream : public std::stringstream {
    public:
        CapturingStringStream(FakeFileSystem* fs, std::string path)
            : fs_(fs), path_(std::move(path)) {}
        ~CapturingStringStream() override {
            fs_->add_file(path_, this->str());
        }
    private:
        FakeFileSystem* fs_;
        std::string path_;
    };

    std::unique_ptr<std::ostream> open_for_write(const fs::path& p) override {
        // The unique_ptr will own the CapturingStringStream. When the unique_ptr
        // is destroyed (goes out of scope), it will call the destructor of
        // CapturingStringStream, which saves the file content.
        return std::make_unique<CapturingStringStream>(this, p.string());
    }
    
    std::unique_ptr<std::istream> open_for_read(const fs::path& p) const override {
        auto it = files_.find(p.string());
        if (it == files_.end()) return nullptr;
        return std::make_unique<std::stringstream>(it->second);
    }

private:
    std::map<std::string, std::string> files_;
    std::set<std::string> directories_;
};

#endif // FAKE_FILE_SYSTEM_H