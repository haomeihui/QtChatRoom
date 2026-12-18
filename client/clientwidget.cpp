#include "clientwidget.h"

#include <QtGlobal>
#include <QRandomGenerator>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QTextEdit>
#include <QListWidget>
#include <QComboBox>
#include <QMessageBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>

ClientWidget::ClientWidget(QWidget *parent)
    : QWidget(parent), m_socket(new QTcpSocket(this))
{
    setWindowTitle("多线程聊天室 — 客户端");
    resize(760, 560);

    m_hostEdit = new QLineEdit("127.0.0.1");
    m_portEdit = new QLineEdit("8888");
    m_portEdit->setMaximumWidth(70);
    m_nameEdit = new QLineEdit("用户" + QString::number(QRandomGenerator::global()->bounded(100, 1000)));
    m_nameEdit->setMaximumWidth(120);
    m_connBtn = new QPushButton("连接服务器");
    m_statusLabel = new QLabel("状态：未连接");
    m_statusLabel->setStyleSheet("color:#c62828; font-weight:bold;");

    m_view = new QTextEdit();
    m_view->setReadOnly(true);
    m_userList = new QListWidget();
    m_targetCombo = new QComboBox();
    m_targetCombo->addItem("所有人（广播）");
    m_input = new QLineEdit();
    m_input->setPlaceholderText("输入消息，回车发送…");
    m_sendBtn = new QPushButton("发送");

    QHBoxLayout *top = new QHBoxLayout;
    top->addWidget(new QLabel("服务器："));
    top->addWidget(m_hostEdit, 1);
    top->addWidget(new QLabel("端口："));
    top->addWidget(m_portEdit);
    top->addWidget(new QLabel("昵称："));
    top->addWidget(m_nameEdit);
    top->addWidget(m_connBtn);
    top->addWidget(m_statusLabel);

    QVBoxLayout *left = new QVBoxLayout;
    left->addWidget(new QLabel("聊天记录："));
    left->addWidget(m_view);
    QVBoxLayout *right = new QVBoxLayout;
    right->addWidget(new QLabel("在线用户："));
    right->addWidget(m_userList);
    QHBoxLayout *mid = new QHBoxLayout;
    mid->addLayout(left, 3);
    mid->addLayout(right, 1);

    QHBoxLayout *bottom = new QHBoxLayout;
    bottom->addWidget(new QLabel("发送给："));
    bottom->addWidget(m_targetCombo);
    bottom->addWidget(m_input, 1);
    bottom->addWidget(m_sendBtn);

    QVBoxLayout *main = new QVBoxLayout(this);
    main->addLayout(top);
    main->addLayout(mid, 1);
    main->addLayout(bottom);

    connect(m_connBtn, &QPushButton::clicked, this, &ClientWidget::toggleConnection);
    connect(m_sendBtn, &QPushButton::clicked, this, &ClientWidget::sendMessage);
    connect(m_input, &QLineEdit::returnPressed, this, &ClientWidget::sendMessage);
    connect(m_socket, &QTcpSocket::connected, this, &ClientWidget::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientWidget::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &ClientWidget::onReadyRead);
    // Qt 5.12 兼容写法：error 信号
    connect(m_socket, &QTcpSocket::errorOccurred, this, &ClientWidget::onError);


    setUiConnected(false);
    appendMessage("请输入昵称与服务器地址，点击“连接服务器”。", "#666666");
}

ClientWidget::~ClientWidget()
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->disconnectFromHost();
}

void ClientWidget::setUiConnected(bool connected)
{
    m_nameEdit->setEnabled(!connected);
    m_hostEdit->setEnabled(!connected);
    m_portEdit->setEnabled(!connected);
    m_connBtn->setText(connected ? "断开连接" : "连接服务器");
    m_input->setEnabled(connected);
    m_sendBtn->setEnabled(connected);
    m_targetCombo->setEnabled(connected);
    if (!connected) {
        m_statusLabel->setText("状态：未连接");
        m_statusLabel->setStyleSheet("color:#c62828; font-weight:bold;");
        m_userList->clear();
        m_targetCombo->clear();
        m_targetCombo->addItem("所有人（广播）");
    }
}

void ClientWidget::toggleConnection()
{
    if (m_socket->state() == QAbstractSocket::UnconnectedState) {
        QString host = m_hostEdit->text().trimmed();
        quint16 port = m_portEdit->text().trimmed().toUShort();
        if (host.isEmpty()) host = "127.0.0.1";
        if (port == 0)     port = 8888;
        m_me = m_nameEdit->text().trimmed();
        if (m_me.isEmpty()) m_me = "匿名用户";
        m_socket->connectToHost(host, port);
        m_statusLabel->setText("状态：连接中…");
        m_statusLabel->setStyleSheet("color:#ef6c00; font-weight:bold;");
    } else {
        m_socket->disconnectFromHost();
    }
}

void ClientWidget::onConnected()
{
    setUiConnected(true);
    m_statusLabel->setText("状态：已连接");
    m_statusLabel->setStyleSheet("color:#2e7d32; font-weight:bold;");
    appendMessage("已连接到服务器。", "#2e7d32");

    QJsonObject obj;
    obj["type"]    = "login";
    obj["sender"]  = m_me;
    obj["content"] = "登录";
    obj["time"]    = QDateTime::currentDateTime().toString("HH:mm:ss");
    m_socket->write(QJsonDocument(obj).toJson(QJsonDocument::Compact) + "\n");
}

void ClientWidget::onDisconnected()
{
    setUiConnected(false);
    appendMessage("与服务器的连接已断开。", "#c62828");
}

void ClientWidget::onError(QAbstractSocket::SocketError err)
{
    Q_UNUSED(err);
    QMessageBox::warning(this, "连接错误",
                         QString("无法连接服务器：%1").arg(m_socket->errorString()));
    setUiConnected(false);
}

void ClientWidget::onReadyRead()
{
    m_buffer += m_socket->readAll();
    int idx;
    while ((idx = m_buffer.indexOf('\n')) != -1) {
        QByteArray line = m_buffer.left(idx);
        m_buffer.remove(0, idx + 1);
        if (!line.isEmpty()) handleJson(line);
    }
}

void ClientWidget::handleJson(const QByteArray &data)
{
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return;
    QJsonObject obj    = doc.object();
    QString type       = obj.value("type").toString();
    QString sender     = obj.value("sender").toString();
    QString content    = obj.value("content").toString();
    QString time       = obj.value("time").toString();

    if (type == "chat") {
        appendMessage(QString("[%1] %2: %3").arg(time, sender, content), "#212121");
    } else if (type == "private") {
        appendMessage(QString("[%1] 【私聊】%2: %3").arg(time, sender, content), "#6a1b9a");
    } else if (type == "system") {
        appendMessage(QString("[%1] 【系统】%2").arg(time, content), "#ef6c00");
    } else if (type == "users") {
        QJsonArray arr = obj.value("users").toArray();
        QStringList names;
        for (const QJsonValue &v : arr) names << v.toString();
        m_userList->clear();
        m_userList->addItems(names);
        QString current = m_targetCombo->currentText();
        m_targetCombo->clear();
        m_targetCombo->addItem("所有人（广播）");
        for (const QString &n : names)
            if (n != m_me) m_targetCombo->addItem(n);
        int i = m_targetCombo->findText(current);
        if (i >= 0) m_targetCombo->setCurrentIndex(i);
    }
}

void ClientWidget::appendMessage(const QString &text, const QString &color)
{
    QString c = color.isEmpty() ? "#212121" : color;
    m_view->append(QString("<span style='color:%1'>%2</span>").arg(c, text.toHtmlEscaped()));
}

void ClientWidget::sendMessage()
{
    if (m_socket->state() != QAbstractSocket::ConnectedState) {
        QMessageBox::information(this, "提示", "尚未连接服务器。");
        return;
    }
    QString text = m_input->text().trimmed();
    if (text.isEmpty()) return;

    QJsonObject obj;
    QString target = m_targetCombo->currentText();
    if (m_targetCombo->currentIndex() == 0 || target.isEmpty()) {
        obj["type"] = "chat";
    } else {
        obj["type"]   = "private";
        obj["target"] = target;
    }
    obj["sender"]  = m_me;
    obj["content"] = text;
    obj["time"]    = QDateTime::currentDateTime().toString("HH:mm:ss");
    m_socket->write(QJsonDocument(obj).toJson(QJsonDocument::Compact) + "\n");
    m_input->clear();
}
