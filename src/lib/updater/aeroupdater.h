/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AEROUPDATER_H
#define AEROUPDATER_H

#include <QObject>
#include <QPointer>
#include <QUrl>

#include "qzcommon.h"

class QNetworkAccessManager;
class QWidget;

// Looks for a newer release of Falkon Aero and hands it to its install wizard.
// Nothing is requested until the user asks for a check.
class FALKON_EXPORT AeroUpdater : public QObject
{
    Q_OBJECT

public:
    struct Release {
        QString version;
        QUrl url;
        QByteArray sha256;
    };

    explicit AeroUpdater(QNetworkAccessManager *network, QWidget *window);

    void check();

    // Reads the answer of the releases API; the url is empty when there is nothing to install
    static Release parseRelease(const QByteArray &json);
    static bool isNewer(const QString &version, const QString &than);

private:
    void offer(const Release &release);
    void download(const Release &release);
    void finish(const QString &message);

    QNetworkAccessManager *m_network;
    QPointer<QWidget> m_window;
};

#endif // AEROUPDATER_H
