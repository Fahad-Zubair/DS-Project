// FraudShield database synchronization client.
// Performs HTTP requests to the configured remote data service.
// This file was reformatted only; request behavior and timeouts are unchanged.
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
        DbConfig c;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return c;
        while (!f.atEnd()) {
            QString line = QString::fromUtf8(f.readLine()).trimmed();
            int eq = line.indexOf('=');
            if (line.startsWith('#') || eq < 0) continue;
            QString k = line.left(eq).trimmed().toLower(), v = line.mid(eq + 1).trimmed();
            if (k == "host") c.host = v;
            else if (k == "port") c.port = v.toInt();
            else if (k == "token") c.token = v;
        }
        return c;
    }
    // Blocking request (fine for small tables). method = "GET" or "PUT". Returns true on HTTP 200.
    inline bool request(const DbConfig& cfg, const QString& method, const QString& table, QByteArray& data, QString& err) {
        QNetworkAccessManager nam;
        QUrl url(QString("http://%1:%2/api/%3").arg(cfg.host).arg(cfg.port).arg(table));
        QNetworkRequest rq(url);
        rq.setRawHeader("X-Token", cfg.token.toUtf8());
        rq.setHeader(QNetworkRequest::ContentTypeHeader, "text/plain; charset=utf-8");
        QNetworkReply* rp = (method == "GET") ? nam.get(rq) : nam.put(rq, data);
        QEventLoop loop;
        QTimer t;
        t.setSingleShot(true);
        QObject::connect(rp, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QObject::connect(&t, &QTimer::timeout, &loop, &QEventLoop::quit);
        t.start(8000);
        loop.exec();
        if (!rp->isFinished()) {
            rp->abort();
            err = "Timeout - is Tailscale connected and the server running?";
            rp->deleteLater();
            return false;
        }
        int code = rp->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (rp->error() != QNetworkReply::NoError || code != 200) {
            err = code == 401 ? "Wrong token" : rp->errorString();
            rp->deleteLater();
            return false;
        }
        if (method == "GET") data = rp->readAll();
        rp->deleteLater();
        return true;
    }
    // Download a table into a local file, so the existing load*FromFile() functions can parse it.
    inline bool pullToFile(const DbConfig& cfg, const QString& table, const QString& path, QString& err) {
        QByteArray d;
        if (!request(cfg, "GET", table, d, err)) return false;
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) {
            err = "Cannot write " + path;
            return false;
        }
        f.write(d);
        return true;
    }
    // Upload a local file (written by the existing save*ToFile() functions) to the server.
    inline bool pushFromFile(const DbConfig& cfg, const QString& table, const QString& path, QString& err) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            err = "Cannot read " + path;
            return false;
        }
        QByteArray d = f.readAll();
        return request(cfg, "PUT", table, d, err);
    }
}
// namespace fsdb
