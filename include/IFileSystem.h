#ifndef I_FILE_SYSTEM_H
#define I_FILE_SYSTEM_H

#include <filesystem>
#include <istream>
#include <memory>
#include <ostream>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

class IFileSystem {
public:
    virtual ~IFileSystem() = default;

    virtual bool create_directories(const fs::path& p, std::error_code& ec) = 0;
    virtual bool exists(const fs::path& p) const = 0;
    virtual bool remove(const fs::path& p, std::error_code& ec) = 0;
    virtual bool is_regular_file(const fs::path& p, std::error_code& ec) const = 0;
    virtual std::vector<fs::path> list_directory(const fs::path& p, std::error_code& ec) const = 0;
    virtual std::unique_ptr<std::ostream> open_for_write(const fs::path& p) = 0;
    virtual std::unique_ptr<std::istream> open_for_read(const fs::path& p) const = 0;
};

#endif // I_FILE_SYSTEM_H