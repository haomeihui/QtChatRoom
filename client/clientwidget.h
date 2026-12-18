#ifndef CLIENTWIDGET_H
#define CLIENTWIDGET_H

#include <QWidget>
#include <QTcpSocket>
#include <QByteArray>

class QLineEdit;
class QPushButton;
class QLabel;
class QTextEdit;
class QListWidget;
class QComboBox;

class ClientWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ClientWidget(QWidget *parent = nullptr);
    ~ClientWidget();

private slots:
    void toggleConnection();
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onError(QAbstractSocket::SocketError err);
    void sendMessage();

private:
    void appendMessage(const QString &text, const QString &color = QString());
    void handleJson(const QByteArray &data);
    void setUiConnected(bool connected);

    QTcpSocket *m_socket;
    QByteArray  m_buffer;                 // TCP 粘包：按 '\n' 分帧
    QString     m_me;                     // 自己的昵称

    QLineEdit   *m_hostEdit;
    QLineEdit   *m_portEdit;
    QLineEdit   *m_nameEdit;
    QPushButton *m_connBtn;
    QLabel      *m_statusLabel;
    QTextEdit   *m_view;
    QListWidget *m_userList;
    QComboBox   *m_targetCombo;
    QLineEdit   *m_input;
    QPushButton *m_sendBtn;
};

#endif // CLIENTWIDGET_H
