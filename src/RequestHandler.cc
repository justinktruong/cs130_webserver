#include "RequestHandler.h"

RequestHandler::RequestHandler(const std::string &path, const std::string &root_dir)
    : path_(path), root_dir_(root_dir)
    {
        // Ensure base_path ends with a slash for consistent path joining
        if (!root_dir_.empty() && root_dir_.back() != '/')
        {
            root_dir_ += '/';
        }
    }