/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "aeroupdater.h"
#include "../config.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QProgressDialog>
#include <QTemporaryDir>
#include <QVersionNumber>

static QNetworkRequest request(const QUrl &url)
{
    QNetworkRequest r(url);
    r.setRawHeader("User-Agent", "falkon-aero-updater");
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    r.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    return r;
}

AeroUpdater::AeroUpdater(QNetworkAccessManager *network, QWidget *window)
    : QObject(window)
    , m_network(network)
    , m_window(window)
{
}

AeroUpdater::Release AeroUpdater::parseRelease(const QByteArray &json)
{
    Release release;
    const QJsonObject root = QJsonDocument::fromJson(json).object();

    release.version = root.value(QSL("tag_name")).toString();
    if (release.version.startsWith(QL1C('v'))) {
        release.version.remove(0, 1);
    }

    const QJsonArray assets = root.value(QSL("assets")).toArray();
    for (const QJsonValue &value : assets) {
        const QJsonObject asset = value.toObject();
        const QString name = asset.value(QSL("name")).toString();
        const QString digest = asset.value(QSL("digest")).toString();
        const QUrl url(asset.value(QSL("browser_download_url")).toString());
        // Only take a file whose content can be verified
        if (name.startsWith(QL1S("falkon-aero-setup")) && name.endsWith(QL1S("x86_64.run"))
                && digest.startsWith(QL1S("sha256:")) && url.scheme() == QL1S("https")) {
            release.url = url;
            release.sha256 = QByteArray::fromHex(digest.mid(7).toLatin1());
            break;
        }
    }

    return release;
}

bool AeroUpdater::isNewer(const QString &version, const QString &than)
{
    return QVersionNumber::compare(QVersionNumber::fromString(version), QVersionNumber::fromString(than)) > 0;
}

void AeroUpdater::check()
{
    const QUrl url(QSL("https://api.github.com/repos/" FALKON_AERO_UPDATE_REPO "/releases/latest"));
    QNetworkReply *reply = m_network->get(request(url));

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 404) {
            finish(tr("No release was found. Releases of a private repository can't be seen."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            finish(tr("Could not check for updates: %1").arg(reply->errorString()));
            return;
        }

        const Release release = parseRelease(reply->readAll());
        if (!isNewer(release.version, QSL(FALKON_AERO_VERSION))) {
            finish(tr("Falkon Aero %1 is up to date.").arg(QSL(FALKON_AERO_VERSION)));
        } else if (release.url.isEmpty()) {
            finish(tr("Version %1 is out, but it has no installer that can be verified.").arg(release.version));
        } else {
            offer(release);
        }
    });
}

void AeroUpdater::offer(const Release &release)
{
    if (qEnvironmentVariableIsEmpty("FALKON_AERO_PREFIX")) {
        finish(tr("Version %1 is out. This copy was not installed with the setup wizard, so update it the way you installed it.").arg(release.version));
        return;
    }

    const auto answer = QMessageBox::question(m_window, tr("Falkon Aero Update"),
            tr("Version %1 is available. You have %2.\n\nDownload and install it? The browser will close.")
            .arg(release.version, QSL(FALKON_AERO_VERSION)));
    if (answer == QMessageBox::Yes) {
        download(release);
    } else {
        deleteLater();
    }
}

void AeroUpdater::download(const Release &release)
{
    QNetworkReply *reply = m_network->get(request(release.url));

    auto *progress = new QProgressDialog(tr("Downloading the update..."), tr("Cancel"), 0, 100, m_window);
    progress->setAttribute(Qt::WA_DeleteOnClose);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->show();

    connect(progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::downloadProgress, progress, [progress](qint64 done, qint64 total) {
        if (total > 0) {
            progress->setValue(int(done * 100 / total));
        }
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, release, progress = QPointer<QProgressDialog>(progress)]() {
        reply->deleteLater();
        if (progress) {
            progress->disconnect(reply);
            progress->close();
        }
        if (reply->error() == QNetworkReply::OperationCanceledError) {
            deleteLater();
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            finish(tr("Download failed: %1").arg(reply->errorString()));
            return;
        }

        const QByteArray data = reply->readAll();
        if (QCryptographicHash::hash(data, QCryptographicHash::Sha256) != release.sha256) {
            finish(tr("The downloaded file is damaged, so it was not installed."));
            return;
        }

        // A folder only this user can read, so nobody can swap the file before it runs
        QTemporaryDir dir;
        dir.setAutoRemove(false);
        QFile file(dir.filePath(QSL("falkon-aero-setup.run")));
        if (!dir.isValid() || !file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) {
            finish(tr("Could not save the update."));
            return;
        }
        file.close();
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

        const QStringList arguments{
            QSL("--update"),
            QSL("--prefix"), qEnvironmentVariable("FALKON_AERO_PREFIX"),
            QSL("--wait-pid"), QString::number(QCoreApplication::applicationPid())
        };
        if (!QProcess::startDetached(file.fileName(), arguments)) {
            finish(tr("Could not start the installer."));
            return;
        }

        QMetaObject::invokeMethod(qApp, "quitApplication");
    });
}

void AeroUpdater::finish(const QString &message)
{
    auto *box = new QMessageBox(QMessageBox::Information, tr("Falkon Aero Update"), message, QMessageBox::Ok, m_window);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
    deleteLater();
}
