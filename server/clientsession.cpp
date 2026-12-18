#include "clientsession.h"
#include <QTcpSocket>
#include <QDebug>

ClientSession::ClientSession(qintptr descriptor, QObject *parent)
    : QObject(parent), m_descriptor(descriptor), m_socket(nullptr)
{
}

ClientSession::~ClientSession()
{
    // m_socket 是本站的子对象，随本对象析构自动释放
    if (m_socket && m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();
}

void ClientSession::init()
{
    // 注意：此函数运行在工作线程，socket 因此归属于工作线程，
    // readyRead/disconnected 也在工作线程触发，不阻塞 GUI 线程。
    m_socket = new QTcpSocket(this);
    m_socket->setSocketDescriptor(m_descriptor);

    connect(m_socket, &QTcpSocket::readyRead, this, &ClientSession::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientSession::onDisconnected);

    emit initFinished(m_descriptor);
}

void ClientSession::onReadyRead()
{
    m_buffer += m_socket->readAll();
    int idx;
    while ((idx = m_buffer.indexOf('\n')) != -1) {
        QByteArray line = m_buffer.left(idx);
        m_buffer.remove(0, idx + 1);
        if (!line.isEmpty())
            emit dataReceived(m_descriptor, line);   // 送回主线程处理
    }
}

void ClientSession::sendData(const QByteArray &data)
{
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState) {
        m_socket->write(data);
        m_socket->flush();
    }
}

void ClientSession::closeConnection()
{
    if (m_socket)
        m_socket->disconnectFromHost();
}

void ClientSession::onDisconnected()
{
    emit disconnected(m_descriptor);
}
