// FraudShield - tiny DB client (talks to fraudshield_server.py over Tailscale)
#include <QtNetwork>
#include <QString>
#include <QByteArray>
#include <QFile>
#include <QEventLoop>
#include <QTimer>
namespace fsdb {
    struct DbConfig {
        QString host, token;
        int port = 8765;
        bool valid() const {
            return !host.isEmpty();
        }
    }
    ;
    // Reads fraudshield_db.txt (host=100.x.y.z, port=8765, token=secret)
    inline DbConfig loadDbConfig(const QString& path = "fraudshield_db.txt") {
        DbConfig config;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return config;
        while (!file.atEnd()) {
            QString line = QString::fromUtf8(file.readLine()).trimmed();
            int equalsPos = line.indexOf('=');
            if (line.startsWith('#') || equalsPos < 0) continue;
            QString key = line.left(equalsPos).trimmed().toLower(), value = line.mid(equalsPos + 1).trimmed();
            if (key == "host") config.host = value;
            else if (key == "port") config.port = value.toInt();
            else if (key == "token") config.token = value;
        }
        return config;
    }
    // Blocking request (fine for small tables). method = "GET" or "PUT". Returns true on HTTP 200.
    inline bool request(const DbConfig& config, const QString& method, const QString& table, QByteArray& data, QString& error) {
        QNetworkAccessManager manager;
        QUrl url(QString("http://%1:%2/api/%3").arg(config.host).arg(config.port).arg(table));
        QNetworkRequest networkRequest(url);
        networkRequest.setRawHeader("X-Token", config.token.toUtf8());
        networkRequest.setHeader(QNetworkRequest::ContentTypeHeader, "text/plain; charset=utf-8");
        QNetworkReply* reply = (method == "GET") ? manager.get(networkRequest) : manager.put(networkRequest, data);
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        timer.start(8000);
        loop.exec();
        if (!reply->isFinished()) {
            reply->abort();
            error = "Timeout - is Tailscale connected and the server running?";
            reply->deleteLater();
            return false;
        }
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || status != 200) {
            error = status == 401 ? "Wrong token" : reply->errorString();
            reply->deleteLater();
            return false;
        }
        if (method == "GET") data = reply->readAll();
        reply->deleteLater();
        return true;
    }
    // Download a table into a local file, so the existing load*FromFile() functions can parse it.
    inline bool pullToFile(const DbConfig& config, const QString& table, const QString& path, QString& error) {
        QByteArray data;
        if (!request(config, "GET", table, data, error)) return false;
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            error = "Cannot write " + path;
            return false;
        }
        file.write(data);
        return true;
    }
    // Upload a local file (written by the existing save*ToFile() functions) to the server.
    inline bool pushFromFile(const DbConfig& config, const QString& table, const QString& path, QString& error) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            error = "Cannot read " + path;
            return false;
        }
        QByteArray data = file.readAll();
        return request(config, "PUT", table, data, error);
    }
}
// namespace fsdb
