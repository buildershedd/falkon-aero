// SPDX-License-Identifier: GPL-3.0-or-later
// Install wizard for falkon-aero. The files to install are appended to this
// executable as a gzip compressed tar, followed by its size and a magic number.

#include <QApplication>
#include <QCheckBox>
#include <QCommandLineParser>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <QWizard>
#include <QtEndian>

static const char Magic[] = "FAEROPK1";
static const char Marker[] = "falkon-aero.manifest";
static const char DesktopFile[] = "falkon-aero.desktop";

struct Options {
    QString prefix;
    bool menuEntry = true;
    bool desktopShortcut = false;
};

static QString defaultPrefix()
{
    return QDir::homePath() + QStringLiteral("/.local/opt/falkon-aero");
}

// Only a folder that is missing, empty or an earlier install may be replaced
static bool mayReplace(const QString &path)
{
    const QFileInfo info(path);
    if (info.isSymLink()) {
        return false;
    }
    if (!info.exists()) {
        return true;
    }
    return info.isDir()
        && (QDir(path).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)
            || QFile::exists(path + QLatin1Char('/') + QLatin1String(Marker)));
}

static QString extractPayload(const QString &target)
{
    QFile self(QCoreApplication::applicationFilePath());
    if (!self.open(QIODevice::ReadOnly) || self.size() < 16 || !self.seek(self.size() - 16)) {
        return QStringLiteral("Cannot read the installer file.");
    }
    const QByteArray footer = self.read(16);
    const quint64 size = qFromLittleEndian<quint64>(footer.constData());
    if (footer.mid(8) != Magic || size > quint64(self.size() - 16)) {
        return QStringLiteral("This installer holds no files to install.");
    }
    self.seek(self.size() - 16 - qint64(size));

    QProcess tar;
    tar.start(QStringLiteral("tar"), {QStringLiteral("-xzf"), QStringLiteral("-"), QStringLiteral("-C"), target});
    if (!tar.waitForStarted()) {
        return QStringLiteral("The tar program is missing.");
    }
    qint64 left = qint64(size);
    while (left > 0) {
        const QByteArray block = self.read(qMin<qint64>(left, 1 << 20));
        if (block.isEmpty() || tar.write(block) != block.size()) {
            return QStringLiteral("Reading the installer failed.");
        }
        left -= block.size();
        while (tar.bytesToWrite() > 0 && tar.waitForBytesWritten(-1)) {
        }
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }
    tar.closeWriteChannel();
    if (!tar.waitForFinished(-1) || tar.exitStatus() != QProcess::NormalExit || tar.exitCode() != 0) {
        return QStringLiteral("Unpacking failed: ") + QString::fromLocal8Bit(tar.readAllStandardError());
    }
    return {};
}

static bool writeFile(const QString &path, const QString &content, bool executable)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(content.toUtf8()) < 0) {
        return false;
    }
    if (executable) {
        file.setPermissions(file.permissions() | QFile::ExeOwner | QFile::ExeGroup | QFile::ExeOther);
    }
    return true;
}

static QString shellQuote(QString s)
{
    s.replace(QLatin1Char('\''), QLatin1String("'\\''"));
    return QLatin1Char('\'') + s + QLatin1Char('\'');
}

static QString launcherPath(const QString &prefix)
{
    return prefix + QStringLiteral("/falkon-aero");
}

static QString launcherScript(const QString &prefix)
{
    return QStringLiteral(
        "#!/bin/sh\n"
        "P=%1\n"
        "export FALKON_AERO_PREFIX=\"$P\"\n"
        "export FALKON_PLUGIN_PATH=\"$P/lib/plugins/falkon\"\n"
        "export LD_LIBRARY_PATH=\"$P/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}\"\n"
        "export XDG_DATA_DIRS=\"$P/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}\"\n"
        "exec \"$P/bin/falkon\" \"$@\"\n").arg(shellQuote(prefix));
}

static QString desktopEntry(const QString &prefix)
{
    // Quoting rules of the Exec key
    QString exec = launcherPath(prefix);
    for (const char c : {'\\', '"', '`', '$'}) {
        exec.replace(QLatin1Char(c), QStringLiteral("\\") + QLatin1Char(c));
    }
    exec.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    exec.replace(QLatin1Char('%'), QLatin1String("%%"));

    return QStringLiteral(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Falkon Aero\n"
        "GenericName=Web Browser\n"
        "Exec=\"%1\" %u\n"
        "Icon=%2\n"
        "Categories=Qt;KDE;Network;WebBrowser;\n"
        "MimeType=text/html;x-scheme-handler/http;x-scheme-handler/https;\n"
        "Terminal=false\n")
        // By path, as the menu doesn't look for icons in the install folder
        .arg(exec, prefix + QStringLiteral("/share/icons/hicolor/scalable/apps/falkon.svg"));
}

// Returns an error message, or nothing on success
static QString install(const Options &options)
{
    const QString prefix = QDir::cleanPath(options.prefix);
    if (!QDir::isAbsolutePath(prefix) || prefix == QDir::rootPath() || prefix == QDir::homePath()) {
        return QStringLiteral("Choose a folder of its own for Falkon Aero.");
    }

    const QString fresh = prefix + QStringLiteral(".new");
    const QString old = prefix + QStringLiteral(".old");
    for (const QString &dir : {prefix, fresh, old}) {
        if (!mayReplace(dir)) {
            return QStringLiteral("%1 already holds other files. Choose another folder.").arg(dir);
        }
    }

    QDir(fresh).removeRecursively();
    if (!QDir().mkpath(fresh)) {
        return QStringLiteral("Cannot create %1.").arg(fresh);
    }
    // Written first, so that a half unpacked folder can be cleaned up next time
    writeFile(fresh + QLatin1Char('/') + QLatin1String(Marker), QString(), false);

    QString error = extractPayload(fresh);
    if (error.isEmpty() && !writeFile(fresh + QStringLiteral("/falkon-aero"), launcherScript(prefix), true)) {
        error = QStringLiteral("Cannot write the launcher.");
    }
    if (!error.isEmpty()) {
        QDir(fresh).removeRecursively();
        return error;
    }

    QDir(old).removeRecursively();
    if (QFileInfo::exists(prefix) && !QDir().rename(prefix, old)) {
        return QStringLiteral("Cannot move the earlier install out of the way.");
    }
    if (!QDir().rename(fresh, prefix)) {
        QDir().rename(old, prefix);
        return QStringLiteral("Cannot move the new files into place.");
    }
    QDir(old).removeRecursively();

    if (options.menuEntry) {
        const QString apps = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
        if (!writeFile(apps + QLatin1Char('/') + QLatin1String(DesktopFile), desktopEntry(prefix), false)) {
            return QStringLiteral("Installed, but the menu entry could not be written.");
        }
    }
    if (options.desktopShortcut) {
        const QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        if (!writeFile(desktop + QLatin1Char('/') + QLatin1String(DesktopFile), desktopEntry(prefix), true)) {
            return QStringLiteral("Installed, but the desktop shortcut could not be written.");
        }
    }
    return {};
}

// Names of system libraries the browser needs that are not installed
static QStringList missingLibraries(const QString &prefix)
{
    QStringList targets{prefix + QStringLiteral("/bin/falkon")};
    QDirIterator it(prefix + QStringLiteral("/lib"), {QStringLiteral("*.so*")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        targets << it.next();
    }

    QProcess ldd;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LD_LIBRARY_PATH"), prefix + QStringLiteral("/lib"));
    ldd.setProcessEnvironment(env);
    QStringList missing;
    for (const QString &target : std::as_const(targets)) {
        ldd.start(QStringLiteral("ldd"), {target});
        ldd.waitForFinished();
        const QStringList lines = QString::fromLocal8Bit(ldd.readAllStandardOutput()).split(QLatin1Char('\n'));
        for (const QString &line : lines) {
            if (line.contains(QLatin1String("=> not found"))) {
                missing << line.section(QLatin1String("=>"), 0, 0).trimmed();
            }
        }
    }
    missing.removeDuplicates();
    return missing;
}

static QLabel *text(const QString &content)
{
    auto *label = new QLabel(content);
    label->setWordWrap(true);
    return label;
}

// Holds back Next until the agreement is accepted
class LicensePage : public QWizardPage
{
public:
    LicensePage()
        : m_accept(new QCheckBox(QStringLiteral("I accept the agreement")))
    {
        connect(m_accept, &QCheckBox::toggled, this, &QWizardPage::completeChanged);
    }

    bool isComplete() const override
    {
        return m_accept->isChecked();
    }

    QCheckBox *m_accept;
};

class Wizard : public QWizard
{
public:
    enum Page { Welcome, License, Folder, Shortcuts, Installing, Finished };

    Wizard(const Options &defaults, bool update)
    {
        setWindowTitle(QStringLiteral("Falkon Aero Setup"));
        setWizardStyle(QWizard::ModernStyle);
        setOption(QWizard::NoBackButtonOnLastPage);
        setOption(QWizard::NoCancelButtonOnLastPage);
        resize(560, 420);

        auto *welcome = new QWizardPage;
        welcome->setTitle(QStringLiteral("Welcome to Falkon Aero Setup"));
        (new QVBoxLayout(welcome))->addWidget(text(QStringLiteral(
            "This will install Falkon Aero, a web browser, for your user account. No administrator password is needed.\n\n"
            "Close Falkon Aero before you continue.")));
        setPage(Welcome, welcome);

        auto *license = new LicensePage;
        license->setTitle(QStringLiteral("License Agreement"));
        auto *licenseLayout = new QVBoxLayout(license);
        licenseLayout->addWidget(text(QStringLiteral(
            "Falkon Aero is free software under the GNU General Public License, version 3 or later.\n"
            "It includes libAeroQt (GNU Affero General Public License, version 3) and SARibbon (MIT License).\n\n"
            "https://www.gnu.org/licenses/gpl-3.0.html\n"
            "https://www.gnu.org/licenses/agpl-3.0.html")));
        licenseLayout->addStretch();
        licenseLayout->addWidget(license->m_accept);
        setPage(License, license);

        auto *folder = new QWizardPage;
        folder->setTitle(QStringLiteral("Choose Install Location"));
        auto *folderLayout = new QVBoxLayout(folder);
        folderLayout->addWidget(text(QStringLiteral("Falkon Aero will be installed in this folder:")));
        m_prefix = new QLineEdit(defaults.prefix);
        folderLayout->addWidget(m_prefix);
        auto *browse = new QPushButton(QStringLiteral("Browse..."));
        folderLayout->addWidget(browse, 0, Qt::AlignRight);
        connect(browse, &QPushButton::clicked, this, [this]() {
            const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Install Location"), QDir::homePath());
            if (!dir.isEmpty()) {
                m_prefix->setText(dir + QStringLiteral("/falkon-aero"));
            }
        });
        setPage(Folder, folder);

        auto *shortcuts = new QWizardPage;
        shortcuts->setTitle(QStringLiteral("Select Additional Tasks"));
        auto *shortcutLayout = new QVBoxLayout(shortcuts);
        m_menuEntry = new QCheckBox(QStringLiteral("Add to the applications menu"));
        m_menuEntry->setChecked(defaults.menuEntry);
        m_desktopShortcut = new QCheckBox(QStringLiteral("Create a desktop shortcut"));
        m_desktopShortcut->setChecked(defaults.desktopShortcut);
        shortcutLayout->addWidget(m_menuEntry);
        shortcutLayout->addWidget(m_desktopShortcut);
        shortcuts->setCommitPage(true);
        shortcuts->setButtonText(QWizard::CommitButton, QStringLiteral("Install"));
        setPage(Shortcuts, shortcuts);

        auto *installing = new QWizardPage;
        installing->setTitle(update ? QStringLiteral("Updating") : QStringLiteral("Installing"));
        auto *installingLayout = new QVBoxLayout(installing);
        installingLayout->addWidget(text(QStringLiteral("Please wait while the files are copied.")));
        auto *progress = new QProgressBar;
        progress->setRange(0, 0);
        installingLayout->addWidget(progress);
        setPage(Installing, installing);

        auto *finished = new QWizardPage;
        auto *finishedLayout = new QVBoxLayout(finished);
        m_result = text(QString());
        m_result->setTextInteractionFlags(Qt::TextSelectableByMouse);
        finishedLayout->addWidget(m_result);
        finishedLayout->addStretch();
        m_launch = new QCheckBox(QStringLiteral("Run Falkon Aero"));
        finishedLayout->addWidget(m_launch);
        setPage(Finished, finished);

        // An update keeps the folder and shortcuts of the first install
        setStartId(update ? Installing : Welcome);

        connect(this, &QWizard::currentIdChanged, this, [this, update](int id) {
            if (id != Installing) {
                return;
            }
            button(QWizard::NextButton)->setEnabled(false);
            button(QWizard::CancelButton)->setEnabled(false);
            QTimer::singleShot(100, this, [this, update]() { runInstall(update); });
        });
    }

    void done(int result) override
    {
        if (currentId() == Installing) {
            return;
        }
        if (result == Accepted && m_launch->isChecked()) {
            QProcess::startDetached(launcherPath(QDir::cleanPath(m_prefix->text())), {});
        }
        QWizard::done(result);
    }

private:
    void runInstall(bool update)
    {
        Options options{m_prefix->text(), m_menuEntry->isChecked(), m_desktopShortcut->isChecked()};
        if (update) {
            options.menuEntry = options.desktopShortcut = false;
        }
        const QString error = install(options);

        QWizardPage *finished = page(Finished);
        if (error.isEmpty()) {
            finished->setTitle(update ? QStringLiteral("Update Complete") : QStringLiteral("Completing Falkon Aero Setup"));
            QString message = QStringLiteral("Falkon Aero has been installed in %1.").arg(QDir::cleanPath(options.prefix));
            const QStringList missing = missingLibraries(QDir::cleanPath(options.prefix));
            if (!missing.isEmpty()) {
                message += QStringLiteral("\n\nIt will not start until these system libraries are installed:\n%1")
                               .arg(missing.join(QLatin1Char('\n')));
            }
            m_result->setText(message);
            m_launch->setChecked(missing.isEmpty());
        } else {
            finished->setTitle(QStringLiteral("Setup Failed"));
            m_result->setText(error);
            m_launch->setChecked(false);
            m_launch->setVisible(false);
        }
        button(QWizard::NextButton)->setEnabled(true);
        next();
    }

    QLineEdit *m_prefix;
    QCheckBox *m_menuEntry;
    QCheckBox *m_desktopShortcut;
    QCheckBox *m_launch;
    QLabel *m_result;
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("falkon-aero-setup"));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOptions({
        {QStringLiteral("prefix"), QStringLiteral("Folder to install into."), QStringLiteral("dir"), defaultPrefix()},
        {QStringLiteral("silent"), QStringLiteral("Install without showing the wizard.")},
        {QStringLiteral("update"), QStringLiteral("Replace an existing install.")},
        {QStringLiteral("wait-pid"), QStringLiteral("Wait for this process to end first."), QStringLiteral("pid")},
    });
    parser.process(app);

    const Options options{parser.value(QStringLiteral("prefix")), true, false};

    bool ok = false;
    const qint64 pid = parser.value(QStringLiteral("wait-pid")).toLongLong(&ok);
    if (ok && pid > 1) {
        const QString proc = QStringLiteral("/proc/%1").arg(pid);
        for (int i = 0; i < 300 && QFile::exists(proc); ++i) {
            QThread::msleep(100);
        }
    }

    if (parser.isSet(QStringLiteral("silent"))) {
        const QString error = install(options);
        if (!error.isEmpty()) {
            QTextStream(stderr) << error << Qt::endl;
            return 1;
        }
        return 0;
    }

    Wizard wizard(options, parser.isSet(QStringLiteral("update")));
    wizard.show();
    return app.exec();
}
