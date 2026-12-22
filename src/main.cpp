// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QCommandLineParser>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include <clocale>
#include <csignal>
#include <sys/socket.h>
#include <unistd.h>

#include "app/application.h"
#include "app/inhibitor.h"
#include "app/legacymigration.h"
#include "app/library.h"
#include "app/mpris.h"
#include "app/playbackcontroller.h"
#include "app/settings.h"
#include "app/singleinstance.h"
#include "core/statestore.h"
#include "engine/mpvplayer.h"
#include "ui/coverprovider.h"
#include "ui/iconprovider.h"

namespace {

int g_signalFd[2] = {-1, -1};
void onTerminationSignal(int)
{
    const char c = 1;
    [[maybe_unused]] const ssize_t n = ::write(g_signalFd[0], &c, 1);
}

// Argumentos são só DADOS: viram caminhos absolutos. Nada passa por um shell e nada vira opção
// do motor; nomes com espaços, aspas, "$(…)", "--" ou acentos chegam exatamente como digitados.
QString resolvePath(const QString &arg)
{
    QString path = arg;
    if (path.startsWith(QLatin1String("file:")))
        path = QUrl(arg).toLocalFile();
    if (path == QLatin1String("~"))
        path = QDir::homePath();
    else if (path.startsWith(QLatin1String("~/")))
        path = QDir::homePath() + path.mid(1);
    return QDir::cleanPath(QFileInfo(QDir::current(), path).absoluteFilePath());
}

}   // namespace

int main(int argc, char *argv[])
{
    // 1) Linha de comando, sem interface: "pmedia --help" e "pmedia --version" funcionam sem tela
    QStringList files;
    bool enqueue = false;
    bool newInstance = false;
    {
        QCoreApplication core(argc, argv);
        core.setApplicationName(QStringLiteral("PMedia"));
        core.setApplicationVersion(QStringLiteral(PMEDIA_VERSION));

        QCommandLineParser parser;
        parser.setApplicationDescription(QStringLiteral(
            "PMedia - reprodutor de mídia do Perspicio OS\n"
            "Listen. Watch. Experience.\n\n"
            "Exemplos:\n"
            "  pmedia\n"
            "  pmedia musica.flac\n"
            "  pmedia filme.mkv\n"
            "  pmedia musica1.mp3 musica2.flac\n"
            "  pmedia ~/Músicas/Álbum\n"
            "  pmedia --enqueue outra.opus"));
        const QCommandLineOption helpOption = parser.addHelpOption();
        const QCommandLineOption versionOption = parser.addVersionOption();
        const QCommandLineOption enqueueOption({QStringLiteral("q"), QStringLiteral("enqueue")},
            QStringLiteral("Só acrescenta à fila do PMedia aberto, sem interromper o que está tocando."));
        const QCommandLineOption newInstanceOption({QStringLiteral("n"), QStringLiteral("new-instance")},
            QStringLiteral("Abre uma janela separada, mesmo com o PMedia já aberto."));
        const QCommandLineOption rootOption(QStringLiteral("allow-root"),
            QStringLiteral("Permite abrir o PMedia como administrador (root). Não recomendado."));
        parser.addOption(enqueueOption);
        parser.addOption(newInstanceOption);
        parser.addOption(rootOption);
        parser.addPositionalArgument(QStringLiteral("arquivos"),
                                     QStringLiteral("Arquivos de áudio ou vídeo, pastas ou listas (M3U, M3U8, PLS)."),
                                     QStringLiteral("[arquivos…]"));
        if (!parser.parse(core.arguments())) {
            QTextStream(stderr) << parser.errorText() << "\nUse pmedia --help para ver as opções.\n";
            return 2;
        }
        if (parser.isSet(helpOption))
            parser.showHelp(0);
        if (parser.isSet(versionOption))
            parser.showVersion();
        if (::geteuid() == 0 && !parser.isSet(rootOption)) {
            QTextStream(stderr) << "O PMedia não deve ser aberto como administrador (root).\n";
            return 1;
        }
        for (const QString &a : parser.positionalArguments()) {
            const QString p = resolvePath(a);
            if (!QFileInfo::exists(p)) {
                QTextStream(stderr) << "pmedia: «" << a << "» não existe.\n";
                continue;
            }
            files << p;
        }
        enqueue = parser.isSet(enqueueOption);
        newInstance = parser.isSet(newInstanceOption);

        // Já existe um PMedia aberto? Entrega os arquivos para ele.
        if (!newInstance && SingleInstance::sendToRunning(files, enqueue))
            return 0;
    }

    // 2) Interface
    // O vídeo é desenhado pela libmpv com OpenGL, direto numa textura do Qt Quick
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("PMedia"));
    app.setOrganizationName(QStringLiteral("Perspicio"));
    app.setApplicationDisplayName(QStringLiteral("PMedia"));
    app.setApplicationVersion(QStringLiteral(PMEDIA_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("pmedia"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("pmedia"), QIcon(QStringLiteral(":/pmedia/icons/pmedia.svg"))));
    // A libmpv exige o separador decimal "." (o Qt ajusta o idioma ao criar o aplicativo)
    std::setlocale(LC_NUMERIC, "C");

    QQuickStyle::setStyle(QStringLiteral("Basic"));
    // Fora do Plasma o tema de ícones pode vir vazio ou "hicolor" (sem ícones de interface)
    if (QIcon::themeName().isEmpty() || QIcon::themeName() == QLatin1String("hicolor"))
        QIcon::setThemeName(QStringLiteral("breeze"));
    QIcon::setFallbackThemeName(QStringLiteral("hicolor"));

    // Dados e associações do Audire (nome antigo), antes de abrir configurações e bancos
    LegacyMigration::fileAssociations();
    LegacyMigration::userData();

    // Ordem de criação = ordem inversa de destruição: o QML (e a superfície de vídeo) some antes
    // do motor, e o motor antes dos bancos de dados
    Settings settings(nullptr);
    StateStore state;
    Library library(nullptr);
    MpvPlayer::Options engineOptions;
    engineOptions.hwdec = settings.hwdec() == QLatin1String("software") ? QStringLiteral("no")
                        : settings.hwdec() == QLatin1String("hardware") ? QStringLiteral("auto")
                                                                        : QStringLiteral("auto-safe");
    MpvPlayer engine(engineOptions);
    if (!engine.isValid()) {
        QTextStream(stderr) << "pmedia: o motor de reprodução (libmpv) não pôde ser iniciado.\n";
        return 1;
    }
    PlaybackController controller(&engine, &state);
    PMediaApp pmediaApp(nullptr);
    Mpris mpris(&controller);
    Inhibitor inhibitor(&controller);

    SingleInstance instance;
    if (!newInstance)
        instance.listen();
    QObject::connect(&instance, &SingleInstance::filesRequested, &app, [&](const QStringList &list, bool onlyEnqueue) {
        if (!list.isEmpty()) {
            if (onlyEnqueue)
                controller.enqueue(list, false);
            else
                controller.open(list, true);
        }
        if (!onlyEnqueue || list.isEmpty())
            pmediaApp.raiseMainWindow();
    });
    QObject::connect(&mpris, &Mpris::raiseRequested, &pmediaApp, &PMediaApp::raiseMainWindow);
    QObject::connect(&mpris, &Mpris::quitRequested, &app, &QCoreApplication::quit);

    // Desligar o computador ou encerrar a sessão: salva a fila e a posição antes de sair
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, g_signalFd) == 0) {
        auto *notifier = new QSocketNotifier(g_signalFd[1], QSocketNotifier::Read, &app);
        QObject::connect(notifier, &QSocketNotifier::activated, &app, [] {
            char c;
            [[maybe_unused]] const ssize_t n = ::read(g_signalFd[1], &c, 1);
            QCoreApplication::exit(0);
        });
        struct sigaction sa = {};
        sa.sa_handler = onTerminationSignal;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = SA_RESTART;
        ::sigaction(SIGTERM, &sa, nullptr);
        ::sigaction(SIGHUP, &sa, nullptr);
    }

    if (files.isEmpty())
        controller.restoreSession();

    QQmlApplicationEngine qml;
    qml.addImageProvider(QStringLiteral("icon"), new IconProvider);
    qml.addImageProvider(QStringLiteral("cover"), new CoverProvider);
    pmediaApp.setEngine(&qml);
    qml.loadFromModule("PMedia", "Main");
    if (qml.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(qml.rootObjects().constFirst());
    pmediaApp.setMainWindow(window);

    // Arquivos da linha de comando: só depois do primeiro quadro, quando a superfície de vídeo
    // (contexto de renderização da libmpv) já existe. Antes disso o motor não teria onde
    // desenhar e o vídeo ficaria preto.
    if (!files.isEmpty() && window) {
        QObject::connect(window, &QQuickWindow::frameSwapped, &controller, [&controller, files, enqueue] {
            QTimer::singleShot(0, &controller, [&controller, files, enqueue] {
                if (enqueue)
                    controller.enqueue(files, false);
                else
                    controller.open(files, true);
            });
        }, Qt::SingleShotConnection);
        window->update();
    }

    // Atualização da biblioteca alguns segundos depois de abrir, com prioridade baixa
    if (settings.scanOnStartup() && !library.folders().isEmpty())
        QTimer::singleShot(4000, &library, [&library] { library.rescan(false); });

    // Medições (docs/DESEMPENHO.md): PMEDIA_BENCH_PROBE=frame imprime o instante do primeiro
    // quadro; =playing, do início da reprodução do arquivo passado na linha de comando
    const QByteArray probe = qgetenv("PMEDIA_BENCH_PROBE");
    if (!probe.isEmpty() && window) {
        auto finish = [] {
            QTextStream(stdout) << "PROBE " << QDateTime::currentMSecsSinceEpoch() << Qt::endl;
            QTimer::singleShot(qEnvironmentVariableIntValue("PMEDIA_BENCH_LINGER"), qApp, &QCoreApplication::quit);
        };
        if (probe == "playing") {
            QObject::connect(&engine, &MpvPlayer::playbackRestarted, qApp, finish, Qt::SingleShotConnection);
        } else {
            QObject::connect(window, &QQuickWindow::frameSwapped, qApp, finish, Qt::SingleShotConnection);
            window->update();
        }
    }

    QObject::connect(&app, &QCoreApplication::aboutToQuit, [&] {
        controller.saveSession();
        library.cancelScan();
    });
    return app.exec();
}
