#ifndef SPDLOG_FMT_EXTERNAL
#define SPDLOG_FMT_EXTERNAL
#include <streambuf>
#endif

#include "model/Config.h"
#include "model/UpdateChecker.h"
#include "presenter/presenter.h"
#include "tracker/TrackerFactory.h"
#include "view/WindowMain.h"
#include "view/i_view.h"
#include <QtWidgets/QApplication>
#include <QtCore/QCoreApplication>
#include <QtCore/QTimer>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <omp.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

// Modern UTF-8 conversion utility
static std::string wstring_to_utf8(const std::wstring& wstr) {
    if (wstr.empty()) return {};

    auto utf8_len = std::wcstombs(nullptr, wstr.c_str(), 0);
    if (utf8_len == static_cast<std::size_t>(-1)) {
        return {};
    }

    std::string utf8_str(utf8_len, '\0');
    std::wcstombs(utf8_str.data(), wstr.c_str(), utf8_len);
    return utf8_str;
}

// Minimal headless view implementation for CLI mode
class HeadlessView : public IView {
public:
    void connect_presenter(IPresenter* presenter) override {
        this->presenter = presenter;
    }
    void show_tracking_data(ConfigData conf) override {}
    void set_tracking_mode(bool is_tracking) override {
        std::cout << (is_tracking ? "Tracking started" : "Tracking stopped") << std::endl;
    }
    ConfigData get_inputs() override {
        // Return default configuration for headless mode
        ConfigData config;
        config.selected_camera = 0;
        config.port = 4242;
        config.ip = "127.0.0.1";
        config.show_video_feed = false;
        return config;
    }
    void update_view_state(ConfigData conf) override {}
    void set_enabled(bool enabled) override {}
    void show_message(const char* msg, MSG_SEVERITY severity) override {
        std::cout << "[" << (severity == MSG_SEVERITY::CRITICAL ? "CRITICAL" : "INFO") << "] " << msg << std::endl;
    }
    void set_shortcuts(bool enabled) override {}
    IView* get_calibration_window() override { return this; }
    void set_visible(bool visible) override {}
    void paint_video_frame(cv::Mat& img) override {}

private:
    IPresenter* presenter = nullptr;
};

void print_usage() {
    std::cout << "Usage: aitrack [options]\n";
    std::cout << "Options:\n";
    std::cout << "  --cli, --headless    Run in CLI mode without GUI\n";
    std::cout << "  --help               Show this help message\n";
    std::cout << "  --camera <id>        Set camera ID (default: 0)\n";
    std::cout << "  --port <port>        Set UDP port (default: 4242)\n";
    std::cout << "  --host <host>        Set UDP host (default: 127.0.0.1)\n";
}

int main( int argc, char *argv[] )
{
    bool headless_mode = false;
    int camera_id = 0;
    int udp_port = 4242;
    std::string udp_host = "127.0.0.1";

    // Parse command line arguments
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--cli" || arg == "--headless") {
            headless_mode = true;
        } else if (arg == "--help") {
            print_usage();
            return 0;
        } else if (arg == "--camera" && i + 1 < argc) {
            camera_id = std::atoi(argv[++i]);
        } else if (arg == "--port" && i + 1 < argc) {
            udp_port = std::atoi(argv[++i]);
        } else if (arg == "--host" && i + 1 < argc) {
            udp_host = argv[++i];
        }
    }
    std::string prefs_path{ "/home/" };
    std::string models_path;
    std::string user{ (const char *)getenv( "USER" ) };

    // Check if local models directory exists, otherwise use system path
    if (std::filesystem::exists("models/")) {
        models_path = "./";
    } else if (std::filesystem::exists("../models/")) {
        models_path = "../";
    } else {
        models_path = "/usr/share/aitrack/";
    }

    prefs_path.append( user );
    prefs_path.append( "/.local/share/aitrack" );

    std::filesystem::path path( prefs_path );
    if ( not std::filesystem::exists( path ) )
    {
        std::filesystem::create_directory( path );
    }

    prefs_path.append( "/" );

    putenv( (char *)"OMP_NUM_THREADS=1" );
    omp_set_num_threads( 1 ); // Disable ONNX paralelization so we dont steal all cpu cores.
    omp_set_dynamic( 0 );

    std::shared_ptr<spdlog::logger> logger;
    try
    {
        logger = spdlog::basic_logger_mt( "aitrack", prefs_path + "log.txt", true );
        logger->flush_on( spdlog::level::info );
    }
    catch ( const spdlog::spdlog_ex &ex )
    {
        std::cout << "Log init failed: " << ex.what() << std::endl;
    }

    logger->info( " ----------  AITRACK LOG   ----------" );

    auto conf_mgr = std::make_unique<ConfigMgr>( "./prefs.ini" );
    logger->info( "Created/Found prefs.ini" );

    auto state = conf_mgr->getConfig();
    if ( state.onnx_set_env_threads )
    {
        std::wstring ws = std::to_wstring( state.onnx_env_threads );
        std::string env_str = "OMP_NUM_THREADS=" + wstring_to_utf8(ws);
        putenv( const_cast<char*>(env_str.c_str()) );
    }
    if ( state.onnx_set_num_threads )
    {
        omp_set_num_threads( state.onnx_num_threads );
    }
    if ( state.onnx_set_dynamic )
    {
        omp_set_dynamic( state.onnx_dynamic );
    }

    if (headless_mode) {
        // CLI mode - use QCoreApplication (no GUI)
        QCoreApplication app(argc, argv);

        HeadlessView headless_view;
        auto t_factory = std::make_unique<TrackerFactory>(models_path + "models/");

        // Override config for CLI mode
        auto cli_config = conf_mgr->getConfig();
        cli_config.selected_camera = camera_id;
        cli_config.port = udp_port;
        cli_config.ip = udp_host;
        cli_config.show_video_feed = false;
        // Set a special marker to indicate headless mode
        cli_config.video_width = -1; // Use as headless mode flag
        conf_mgr->updateConfig(cli_config);

        Presenter p((IView &)headless_view, std::move(t_factory), std::move(conf_mgr));
        logger->info("CLI mode initialized");

        // Start tracking automatically
        std::cout << "Starting tracking in headless mode..." << std::endl;
        p.toggle_tracking();

        // Set up signal handling for graceful shutdown
        QTimer::singleShot(100, [&]() {
            std::cout << "Tracking active. Press Ctrl+C to stop." << std::endl;
        });

        return app.exec();
    } else {
        // GUI mode
        QApplication app(argc, argv);

        WindowMain w;
        w.show();

        auto t_factory = std::make_unique<TrackerFactory>(models_path + "models/");

        Presenter p((IView &)w, std::move(t_factory), std::move(conf_mgr));
        logger->info("App initialized");

        return app.exec();
    }
}
