// main.cpp — paczapanel entry point.
//
// `paczapanel --gui` launches the Qt6 GUI (src/gui/mainwindow.cpp).
// Any other invocation dispatches to the command-line interface
// (src/cli.cpp). The GUI runs in-process — no sudo subprocess needed
// (udev rules grant plugdev access to the HID devices).

#include "cli.h"
#include "gui/mainwindow.h"

#include <QApplication>

#include <cstdio>
#include <cstring>
#include <exception>

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--gui") == 0) {
            QApplication app(argc, argv);
            app.setApplicationName("paczapanel");
            app.setApplicationDisplayName("Pacza Control Center");
            pacza::MainWindow window;
            window.show();
            return app.exec();
        }
    }

    try {
        return pacza::run_cli(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "ERROR: %s\n", e.what());
        return 1;
    }
}
