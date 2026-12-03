#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>

/**
 * Servidor HTTP falso para os testes de rede: grava cada pedido (método,
 * caminho, cabeçalhos, corpo) e responde o que o teste programou para aquele
 * caminho, com atraso opcional. Sem dependências além do Qt Network.
 */
class MockHttp : public QObject
{
public:
    struct Request {
        QByteArray method;
        QByteArray path;
        QHash<QByteArray, QByteArray> headers; ///< nomes em minúsculas
        QByteArray body;
    };
    struct Response {
        int status = 200;
        QByteArray body;
        int delayMs = 0;
        /// Vira o cabeçalho Location (redirecionamento), quando preenchido.
        QByteArray location = {};
    };
    QList<Request> requests;
    QHash<QByteArray, QList<Response>> routes; ///< caminho (sem query) → respostas em ordem

    MockHttp()
    {
        m_server.listen(QHostAddress::LocalHost);
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = m_server.nextPendingConnection()) {
                auto *buffer = new QByteArray;
                connect(s, &QTcpSocket::readyRead, this, [this, s, buffer] {
                    buffer->append(s->readAll());
                    const qsizetype headerEnd = buffer->indexOf("\r\n\r\n");
                    if (headerEnd < 0) {
                        return;
                    }
                    const QByteArray head = buffer->left(headerEnd);
                    const QList<QByteArray> lines = head.split('\n');
                    Request r;
                    const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
                    r.method = first.value(0);
                    r.path = first.value(1);
                    for (int i = 1; i < lines.size(); ++i) {
                        const QByteArray line = lines[i].trimmed();
                        const qsizetype colon = line.indexOf(':');
                        if (colon > 0) {
                            r.headers.insert(line.left(colon).trimmed().toLower(), line.mid(colon + 1).trimmed());
                        }
                    }
                    const int length = r.headers.value("content-length").toInt();
                    if (buffer->size() < headerEnd + 4 + length) {
                        return;
                    }
                    r.body = buffer->mid(headerEnd + 4, length);
                    delete buffer;
                    s->disconnect(this);
                    requests.append(r);
                    QByteArray key = r.path;
                    const qsizetype q = key.indexOf('?');
                    if (q >= 0) {
                        key.truncate(q);
                    }
                    QList<Response> &queue = routes[key];
                    const Response resp = queue.isEmpty() ? Response{404, "{}", 0}
                                                          : (queue.size() > 1 ? queue.takeFirst() : queue.first());
                    QTimer::singleShot(resp.delayMs, s, [s, resp] {
                        QByteArray out = "HTTP/1.1 " + QByteArray::number(resp.status) + " X\r\nContent-Type: application/json\r\n"
                                         + (resp.location.isEmpty() ? QByteArray() : "Location: " + resp.location + "\r\n")
                                         + "Content-Length: " + QByteArray::number(resp.body.size()) + "\r\nConnection: close\r\n\r\n" + resp.body;
                        s->write(out);
                        s->disconnectFromHost();
                    });
                    connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                });
            }
        });
    }
    QString base(const QString &prefix = QStringLiteral("/v1")) const
    {
        return QStringLiteral("http://127.0.0.1:%1%2").arg(m_server.serverPort()).arg(prefix);
    }

private:
    QTcpServer m_server;
};
