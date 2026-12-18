#include "logtask.h"
#include <QFile>
#include <QTextStream>

QMutex LogTask::m_fileMutex;

LogTask::LogTask(const QString &line, QSemaphore *sem)
    : m_line(line), m_sem(sem)
{
}

void LogTask::run()
{
    if (m_sem)
        m_sem->acquire(1);              // P 操作：申请许可

    {
        QMutexLocker locker(&m_fileMutex);
        QFile file("server.log");
        if (file.open(QIODevice::Append | QIODevice::Text)) {
            QTextStream out(&file);
            out << m_line << "\n";
        }
    }

    if (m_sem)
        m_sem->release(1);              // V 操作：归还许可
}
