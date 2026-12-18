#ifndef LOGTASK_H
#define LOGTASK_H

#include <QRunnable>
#include <QString>
#include <QMutex>
#include <QSemaphore>

/*
 * LogTask 是放入 QThreadPool 的异步任务：把一行日志写入文件。
 * 用 QSemaphore 限制“同时写日志的线程数”（演示线程同步中的信号量），
 * 再用 QMutex 保护文件句柄，避免多线程交叉写坏文件。
 */
class LogTask : public QRunnable
{
public:
    explicit LogTask(const QString &line, QSemaphore *sem = nullptr);
    void run() override;

private:
    QString    m_line;
    QSemaphore *m_sem;
    static QMutex m_fileMutex;
};

#endif // LOGTASK_H
