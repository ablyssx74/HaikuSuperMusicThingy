/*
 * Copyright 2026, ablyss supermusicthingy@epluribusunix.net
 * All rights reserved. Distributed under the terms of the MIT license.
 */
#include "MainWindow.h"

#include <QApplication>
#include <QIcon>
#include <QSocketNotifier>

#include <csignal>
#include <fcntl.h>
#include <unistd.h>

namespace {
int gTermPipe[2] = {-1, -1};
void onTerm(int)
{
    const char byte = 1;
    if (write(gTermPipe[1], &byte, 1) != 1) {
    }
}
} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("HaikuSuperMusicThingy");
    app.setOrganizationName("SuperMusicThingy");
    app.setWindowIcon(QIcon(":/icons/icon.svg"));
    app.setQuitOnLastWindowClosed(false);

    MainWindow window;
    window.show();

    // SIGTERM (the update window's "Restart", or the session ending) leaves the way "Quit" does
    if (pipe2(gTermPipe, O_CLOEXEC | O_NONBLOCK) == 0) {
        auto* asked = new QSocketNotifier(gTermPipe[0], QSocketNotifier::Read, &app);
        QObject::connect(asked, &QSocketNotifier::activated, &app, [&window, asked]() {
            asked->setEnabled(false);
            window.quitApplication();
        });
        std::signal(SIGTERM, onTerm);
    }

    return app.exec();
}
