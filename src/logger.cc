#include "logger.h"
#include <boost/stacktrace.hpp>
#include <cstdlib>
#include <filesystem>

namespace logging = boost::log;
namespace keywords = boost::log::keywords;
namespace expr = boost::log::expressions;

// --- Helper for exception logging ---
void log_exception(const std::exception &e)
{
    BOOST_LOG_TRIVIAL(error) << "Exception caught: " << e.what();
    BOOST_LOG_TRIVIAL(debug) << "Stacktrace:\n"
                             << boost::stacktrace::stacktrace();
}

#include <boost/log/attributes/current_thread_id.hpp>
// ... other necessary includes

void init_logging()
{
    std::string log_dir;

    // --- Determine log directory based on environment (unchanged logic) ---
    if (const char *env_p = std::getenv("LOG_DIR"))
    {
        BOOST_LOG_TRIVIAL(info) << "Using LOG_DIR from environment: " << env_p;
        log_dir = env_p; // e.g., host-mounted volume
    }
    else
    {
        std::string local_path = "../logs";

        if (std::filesystem::exists(local_path) || std::filesystem::create_directory(local_path))
        {
            log_dir = local_path;
            BOOST_LOG_TRIVIAL(info) << "Using local repository log directory: " << log_dir;
        }
        else
        {
            log_dir = "/tmp/minion_logs";
            BOOST_LOG_TRIVIAL(info) << "Using temporary log directory (for docker): " << log_dir;
        }
    }

    try
    {
        std::filesystem::create_directories(log_dir);
    }
    catch (const std::exception &e)
    {
        BOOST_LOG_TRIVIAL(error) << "[warning] Failed to create log directory (" << log_dir << "): "
                                 << e.what() << "\nFalling back to /tmp/minion_logs.";
        log_dir = "/tmp/minion_logs";
        std::filesystem::create_directories(log_dir);
    }

    // --- File log sink (with Thread ID and updated rotation logic) ---
    logging::add_file_log(
        keywords::file_name = log_dir + "/server_%Y-%m-%d.log",
        keywords::open_mode = std::ios_base::app,
        keywords::scan_method = logging::sinks::file::scan_matching,
        keywords::rotation_size = 10 * 1024 * 1024,
        keywords::time_based_rotation = logging::sinks::file::rotation_at_time_point(0, 0, 0),
        keywords::target_file_name = log_dir + "/server_%Y-%m-%d_%H-%M-%S.log.bak",
        keywords::auto_flush = true,
        // *** MODIFIED FORMAT TO INCLUDE THREAD ID ***
        keywords::format = (expr::stream
                            << "[" << expr::format_date_time<boost::posix_time::ptime>("TimeStamp", "%Y-%m-%d %H:%M:%S")
                            << "] "
                            << "[TID:" << expr::attr<boost::log::attributes::current_thread_id::value_type>("ThreadID")
                            << "] [" << boost::log::trivial::severity
                            << "] " << expr::smessage));

    // --- Console sink (stdout for Docker/Cloud) ---
    logging::add_console_log(
        std::clog,
        keywords::format = (expr::stream
                            << "[" << expr::format_date_time<boost::posix_time::ptime>("TimeStamp", "%Y-%m-%d %H:%M:%S")
                            << "] "
                            << "[TID:" << expr::attr<boost::log::attributes::current_thread_id::value_type>("ThreadID")
                            << "] [" << boost::log::trivial::severity
                            << "] " << expr::smessage));

    // --- Common attributes ---
    // Register current thread ID attribute for logging
    logging::add_common_attributes();
    logging::core::get()->add_global_attribute("ThreadID", boost::log::attributes::current_thread_id());

    // --- Lowest filter so info/debug are logged ---
    logging::core::get()->set_filter(logging::trivial::severity >= logging::trivial::trace);

    BOOST_LOG_TRIVIAL(info) << "Logging initialized. Final log directory: " << log_dir;
}
