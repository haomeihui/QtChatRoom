#ifndef SERVERWIDGET_H
#define SERVERWIDGET_H

#include <QWidget>
#include <QTcpServer>
#include <QMap>
#include <QMutex>
#include <QSemaphore>
#include <QThread>
#include <QJsonObject>

class QThreadPool;
class ClientSession;
class QListWidget;
class QTextEdit;
class QLineEdit;
class QPushButton;
class QLabel;

/* 重写 incomingConnection：直接拿到 socket 描述符交给工作线程，
 * 避免在主线程创建 QTcpSocket 后析构时关闭该描述符。 */
class MyTcpServer : public QTcpServer
{
    Q_OBJECT
public:
    explicit MyTcpServer(QObject *parent = nullptr) : QTcpServer(parent) {}
signals:
    void newDescriptor(qintptr descriptor);
protected:
    void incomingConnection(qintptr handle) override { emit newDescriptor(handle); }
};

struct ClientInfo {
    ClientSession *session;
    QThread       *thread;
    QString        name;
};

class ServerWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ServerWidget(QWidget *parent = nullptr);
    ~ServerWidget();

private slots:
    void toggleServer();
    void onNewDescriptor(qintptr descriptor);
    void onClientData(qintptr descriptor, const QByteArray &data);
    void onClientDisconnected(qintptr descriptor);

private:
    void broadcast(const QByteArray &data, qintptr except = -1);
    void sendToClient(qintptr descriptor, const QByteArray &data);
    void updateUserList();
    void appendLog(const QString &line);
    QByteArray makeMessage(const QString &type, const QString &sender,
                           const QString &content, const QString &target = QString(),
                           const QString &time = QString());
    QByteArray makeUsersMessage();

    MyTcpServer             *m_server;
    QThreadPool             *m_pool;        // 异步日志线程池
    QMap<qintptr, ClientInfo> m_clients;    // descriptor -> 会话/线程/昵称
    QMutex                   m_mutex;       // 保护共享客户端表（线程同步）
    QSemaphore               m_logSem;      // 限制并发写日志线程数（信号量）
    bool                     m_running;

    QLineEdit  *m_portEdit;
    QPushButton *m_startBtn;
    QLabel     *m_statusLabel;
    QListWidget *m_userList;
    QTextEdit  *m_logView;
};

#endif // SERVERWIDGET_H
