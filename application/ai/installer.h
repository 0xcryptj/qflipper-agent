#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>

#include <functional>

class QProcess;
class DeviceMetrics;
class AbstractOperation;

namespace Flipper {
namespace Zero {
class ProtobufSession;
}}

// Everything that brings files to the Flipper: apps from the official catalog, files from GitHub and other sites,
// files the AI wrote. Also installs Marauder on ESP32 add-on boards: either over the board's
// own USB port, or by putting the files on the SD card for the ESP Flasher app, which uses the GPIO pins.
// Apps and firmware are checked against the checksum their publisher gives. One job at a time.
class Installer : public QObject
{
    Q_OBJECT

public:
    using Session = std::function<Flipper::Zero::ProtobufSession*()>;
    // The text starts with "Error: " if the job failed
    using Done = std::function<void(const QString &text)>;

    Installer(const DeviceMetrics *metrics, const Session &session, QObject *parent = nullptr);

    static bool handles(const QString &tool);
    void run(const QString &tool, const QJsonObject &args, const Done &done);
    void cancel();

    const QString &progress() const;

signals:
    void progressChanged();

private:
    using Next = std::function<void()>;
    using NextData = std::function<void(const QByteArray &data)>;

    struct File {
        QString path;
        QByteArray data;
    };

    struct Segment {
        QString role;
        quint32 offset;
        QByteArray data;
    };

    void finish(const QString &text);
    void setProgress(const QString &text);

    void download(const QUrl &url, const QString &what, const NextData &next);
    void whenDone(AbstractOperation *operation, const Next &next);

    void findApps(const QString &query, int limit, const std::function<void(const QJsonArray &apps)> &next);
    void searchApps(const QString &query);
    void installApp(const QString &alias);

    // Some firmware sorts apps into subfolders. Tells where the app is now, or path if it is not installed.
    void findInstalled(const QString &path, QStringList directories, const std::function<void(const QString &path)> &next);

    void loadBoards(const Next &next);
    void listBoards();
    void loadSegments(const QJsonObject &board, bool isUpdate, const std::function<void(const QList<Segment> &segments)> &next);
    void unpackSegments(QJsonArray pending, QList<Segment> ready, const std::function<void(const QList<Segment> &segments)> &next);
    void prepareSdCard(const QString &boardId);

    void flashBoard(const QString &boardId, QString port, bool isUpdate);
    void loadEsptool(const std::function<void(const QString &program)> &next);
    void runEsptool(const QString &program, const QString &port, const QJsonObject &board, bool isUpdate, const QList<Segment> &segments);

    void searchGitHub(const QString &query);
    void listGitHub(const QString &repo, const QString &filter);
    void readOnline(const QUrl &url);
    void downloadFiles(QJsonArray pending, QList<File> ready);
    void moveFile(const QString &from, const QString &to);

    void makeDirectory(const QString &path, const Next &next);
    void sendFiles(QList<File> files, bool canReplace, const Next &next);

    static const QStringList boardPorts();
    const QJsonObject findBoard(const QString &id) const;

    const DeviceMetrics *m_metrics;
    Session m_session;
    QNetworkAccessManager m_network;

    Done m_done;
    int m_job; // Changes whenever pending callbacks become stale
    QString m_progress;

    QByteArray m_release;
    QJsonObject m_manifest;
};
