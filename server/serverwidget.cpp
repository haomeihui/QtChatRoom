#include "serverwidget.h"
#include "clientsession.h"
#include "logtask.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QThreadPool>
#include <QJsonArray>
#include <QJsonDocument>
#include <QDateTime>
#include <QPushButton>
#include <QDebug>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QTextEdit>


ServerWidget::ServerWidget(QWidget *parent)
    : QWidget(parent), m_logSem(2), m_running(false)
{
    setWindowTitle("多线程聊天室 — 服务器");
    resize(780, 560);

    m_server = new MyTcpServer(this);
    m_pool   = QThreadPool::globalInstance();
    m_pool->setMaxThreadCount(4);            // 日志任务线程池规模：最多 2 个线程同时写日志

    m_portEdit    = new QLineEdit("8888");
    m_portEdit->setMaximumWidth(80);
    m_startBtn    = new QPushButton("启动服务器");
    m_statusLabel = new QLabel("状态：已停止");
    m_statusLabel->setStyleSheet("color:#c62828; font-weight:bold;");
    m_userList    = new QListWidget();
    m_logView     = new QTextEdit();
    m_logView->setReadOnly(true);

    QHBoxLayout *top = new QHBoxLayout;
    top->addWidget(new QLabel("监听端口："));
    top->addWidget(m_portEdit);
    top->addWidget(m_startBtn);
    top->addStretch();
    top->addWidget(m_statusLabel);

    QVBoxLayout *left = new QVBoxLayout;
    left->addWidget(new QLabel("服务器日志："));
    left->addWidget(m_logView);
    QVBoxLayout *right = new QVBoxLayout;
    right->addWidget(new QLabel("在线用户："));
    right->addWidget(m_userList);
    QHBoxLayout *mid = new QHBoxLayout;
    mid->addLayout(left, 3);
    mid->addLayout(right, 1);

    QVBoxLayout *main = new QVBoxLayout(this);
    main->addLayout(top);
    main->addLayout(mid, 1);

    connect(m_startBtn, &QPushButton::clicked, this, &ServerWidget::toggleServer);
    connect(m_server, &MyTcpServer::newDescriptor, this, &ServerWidget::onNewDescriptor);

    appendLog("服务器就绪，点击“启动服务器”开始监听。");
}

ServerWidget::~ServerWidget()
{
    m_server->close();
}

void ServerWidget::toggleServer()
{
    if (!m_running) {
        quint16 port = m_portEdit->text().trimmed().toUShort();
        if (port == 0) port = 8888;
        if (!m_server->listen(QHostAddress::Any, port)) {
            QMessageBox::warning(this, "启动失败", m_server->errorString());
            return;
        }
        m_running = true;
        m_startBtn->setText("停止服务器");
        m_statusLabel->setText(QString("状态：运行中（端口 %1）").arg(port));
        m_statusLabel->setStyleSheet("color:#2e7d32; font-weight:bold;");
        appendLog(QString("服务器已启动，监听端口 %1").arg(port));
    } else {
        m_server->close();
        QMutexLocker locker(&m_mutex);
        QList<ClientSession *> sessions;
        for (auto it = m_clients.begin(); it != m_clients.end(); ++it)
            sessions << it->session;
        locker.unlock();
        for (ClientSession *s : sessions)
            QMetaObject::invokeMethod(s, "closeConnection", Qt::QueuedConnection);
        m_running = false;
        m_startBtn->setText("启动服务器");
        m_statusLabel->setText("状态：已停止");
        m_statusLabel->setStyleSheet("color:#c62828; font-weight:bold;");
        appendLog("服务器已停止，所有连接已断开。");
    }
}

void ServerWidget::onNewDescriptor(qintptr descriptor)
{
    // 一个客户端连接 = 一个工作线程（worker-object + moveToThread 模式）
    ClientSession *session = new ClientSession(descriptor);
    QThread *thread = new QThread(this);
    session->moveToThread(thread);

    ClientInfo info;
    info.session = session;
    info.thread  = thread;
    info.name    = QString();
    {
        QMutexLocker locker(&m_mutex);
        m_clients.insert(descriptor, info);
    }

    connect(thread, &QThread::started, session, &ClientSession::init);
    connect(session, &ClientSession::dataReceived, this, &ServerWidget::onClientData);
    connect(session, &ClientSession::disconnected, this, &ServerWidget::onClientDisconnected);
    // 会话销毁 -> 线程退出；线程结束 -> 自毁（全程无阻塞 GUI）
    connect(session, &QObject::destroyed, thread, &QThread::quit);
    connect(thread, &QThread::finished, thread, &QThread::deleteLater);

    thread->start();
    appendLog(QString("接受连接 fd=%1，分配工作线程 %2")
              .arg(descriptor).arg(reinterpret_cast<quintptr>(thread), 0, 16));
}

QByteArray ServerWidget::makeMessage(const QString &type, const QString &sender,
                                     const QString &content, const QString &target,
                                     const QString &time)
{
    QJsonObject obj;
    obj["type"]    = type;
    obj["sender"]  = sender;
    obj["content"] = content;
    if (!target.isEmpty()) obj["target"] = target;
    obj["time"] = time.isEmpty() ? QDateTime::currentDateTime().toString("HH:mm:ss") : time;
    return QJsonDocument(obj).toJson(QJsonDocument::Compact) + "\n";
}

QByteArray ServerWidget::makeUsersMessage()
{
    QMutexLocker locker(&m_mutex);
    QStringList names;
    for (auto it = m_clients.begin(); it != m_clients.end(); ++it)
        if (!it->name.isEmpty()) names << it->name;
    locker.unlock();
    names.sort();

    QJsonArray arr;
    for (const QString &n : names) arr.append(n);
    QJsonObject obj;
    obj["type"]    = "users";
    obj["sender"]  = "系统";
    obj["content"] = QString("当前在线 %1 人").arg(names.size());
    obj["users"]   = arr;
    obj["time"]    = QDateTime::currentDateTime().toString("HH:mm:ss");
    return QJsonDocument(obj).toJson(QJsonDocument::Compact) + "\n";
}

void ServerWidget::sendToClient(qintptr descriptor, const QByteArray &data)
{
    QMutexLocker locker(&m_mutex);
    ClientSession *s = m_clients.contains(descriptor)
                       ? m_clients.value(descriptor).session : nullptr;
    locker.unlock();
    if (s)
        QMetaObject::invokeMethod(s, "sendData", Qt::QueuedConnection,
                                  Q_ARG(QByteArray, data));
}

void ServerWidget::broadcast(const QByteArray &data, qintptr except)
{
    QMutexLocker locker(&m_mutex);
    QList<qintptr> keys = m_clients.keys();
    locker.unlock();
    for (qintptr fd : keys) {
        if (fd == except) continue;
        sendToClient(fd, data);
    }
}

void ServerWidget::updateUserList()
{
    QMutexLocker locker(&m_mutex);
    QStringList names;
    for (auto it = m_clients.begin(); it != m_clients.end(); ++it)
        if (!it->name.isEmpty()) names << it->name;
    locker.unlock();
    names.sort();

    m_userList->clear();
    m_userList->addItems(names);
    broadcast(makeUsersMessage());           // 用户列表变更同步给所有客户端
}

void ServerWidget::appendLog(const QString &line)
{
    QString full = QString("[%1] %2")
                   .arg(QDateTime::currentDateTime().toString("HH:mm:ss"))
                   .arg(line);
    m_logView->append(full);
    m_pool->start(new LogTask(full, &m_logSem));   // 异步落盘，不卡界面
}

void ServerWidget::onClientData(qintptr descriptor, const QByteArray &data)
{
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        appendLog(QString("[警告] fd=%1 发送了非法 JSON，已忽略").arg(descriptor));
        return;
    }
    QJsonObject obj  = doc.object();
    QString type     = obj.value("type").toString();
    QString sender   = obj.value("sender").toString().trimmed();
    QString content  = obj.value("content").toString();
    QString target   = obj.value("target").toString();
    QString time     = obj.value("time").toString();

    if (type == "login") {
        if (sender.isEmpty()) sender = QString("游客%1").arg(descriptor);
        {
            QMutexLocker locker(&m_mutex);
            if (m_clients.contains(descriptor)) m_clients[descriptor].name = sender;
        }
        appendLog(QString("[登录] %1 (fd=%2)").arg(sender).arg(descriptor));
        sendToClient(descriptor, makeUsersMessage());
        sendToClient(descriptor, makeMessage("system", "系统",
                                             QString("欢迎 %1 加入聊天室！").arg(sender)));
        broadcast(makeMessage("system", "系统", sender + " 加入了聊天室"), descriptor);
        updateUserList();
    } else if (type == "chat") {
        appendLog(QString("[广播] %1: %2").arg(sender, content));
        broadcast(makeMessage("chat", sender, content, QString(), time));
    } else if (type == "private") {
        qintptr targetFd = -1;
        {
            QMutexLocker locker(&m_mutex);
            for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
                if (it->name == target) { targetFd = it.key(); break; }
            }
        }
        if (targetFd != -1) {
            sendToClient(targetFd, makeMessage("private", sender, content, sender, time));
            sendToClient(descriptor, makeMessage("system", "系统",
                                                 QString("私聊消息已送达 %1").arg(target)));
            appendLog(QString("[私聊] %1 -> %2: %3").arg(sender, target, content));
        } else {
            sendToClient(descriptor, makeMessage("system", "系统",
                                                 QString("用户 %1 不在线").arg(target)));
        }
    } else if (type == "heartbeat") {
        // 心跳保活，仅记录
    } else {
        appendLog(QString("[警告] 未知消息类型: %1").arg(type));
    }
}

void ServerWidget::onClientDisconnected(qintptr descriptor)
{
    QMutexLocker locker(&m_mutex);
    if (!m_clients.contains(descriptor)) { locker.unlock(); return; }
    ClientInfo info = m_clients.take(descriptor);
    QString name = info.name;
    locker.unlock();

    // 会话对象在工作中自毁 -> 触发线程 quit -> finished -> deleteLater
    info.session->deleteLater();

    if (!name.isEmpty()) {
        appendLog(QString("[退出] %1 (fd=%2)").arg(name).arg(descriptor));
        broadcast(makeMessage("system", "系统", name + " 离开了聊天室"));
    }
    updateUserList();
}
