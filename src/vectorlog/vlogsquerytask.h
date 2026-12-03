#ifndef VLOGSQUERYTASK_H
#define VLOGSQUERYTASK_H

#include <QObject>
#include <QDir>
#include <QDateTime>
#include <QFile>
#include <QTextStream>

#include "vlogsclient.h"
#include "vlogsconfig.h"

// 协调一次远程查询的完整生命周期：
// 构造 query → 调用 API → 写入临时文件 → 通知主窗口
class VLogsQueryTask : public QObject {
    Q_OBJECT

  public:
    VLogsQueryTask( QObject* parent = nullptr );

    // 执行查询
    void execute( const VLogsService& service,
                  const QString& k8sCluster,
                  const QString& keyword,
                  const QString& exclude,
                  const QString& start,
                  const QString& end,
                  const VLogsConfig& config );

    // 取消当前查询
    void abort();

    bool isBusy() const;

  signals:
    void fileReady( const QString& tempFilePath, const QString& tabTitle );
    void queryFailed( const QString& errorMessage );
    void queryStarted();
    void queryFinished();

  private slots:
    void onQueryFinished( const QString& responseText );
    void onQueryFailed( const QString& errorMessage );

  private:
    QString buildQuery( const VLogsService& service,
                        const QString& keyword,
                        const QString& exclude,
                        const QString& k8sCluster ) const;
    // 将排除输入构造为 LogsQL 排除语法：每个词/短语前加 '-'
    QString buildExcludeClause( const QString& exclude ) const;
    QString extractMessages( const QString& responseText ) const;
    QString generateTempPath() const;
    QString generateTabTitle( const VLogsService& service ) const;

    VLogsClient* client_;
    VLogsService currentService_;
};

#endif
