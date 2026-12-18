#ifndef CLIENTSESSION_H
#define CLIENTSESSION_H

#include <QObject>
#include <QByteArray>

class QTcpSocket;

/*
 * ClientSession 是“一个客户端连接 = 一个工作线程”中的工作对象。
 * 它被 moveToThread() 到独立 QThread，所有槽都在该工作线程执行。
 * 主线程通过 QueuedConnection 调用 sendData()/closeConnection()，
 * 工作线程通过 dataReceived()/disconnected() 信号把事件送回主线程。
 */
class ClientSession : public QObject
{
    Q_OBJECT
public:
    explicit ClientSession(qintptr descriptor, QObject *parent = nullptr);
    ~ClientSession();

    qintptr descriptor() const { return m_descriptor; }

signals:
    void initFinished(qintptr descriptor);
    void dataReceived(qintptr descriptor, const QByteArray &data);
    void disconnected(qintptr descriptor);

public slots:
    void init();                              // 工作线程内创建 socket 并绑定信号
    void sendData(const QByteArray &data);    // 主线程 -> 工作线程（Queued）
    void closeConnection();                   // 主线程 -> 工作线程（Queued）

private slots:
    void onReadyRead();
    void onDisconnected();

private:
    qintptr    m_descriptor;
    QTcpSocket *m_socket;
    QByteArray m_buffer;                      // 处理 TCP 粘包：按 '\n' 分帧
};

#endif // CLIENTSESSION_H
