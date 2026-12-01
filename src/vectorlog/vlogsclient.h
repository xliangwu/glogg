#ifndef VLOGSCLIENT_H
#define VLOGSCLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

class VLogsClient : public QObject {
    Q_OBJECT

  public:
    struct QueryParams {
        QString query;      // 完整查询语句
        QString start;      // 如 "5m" 或 RFC3339
        QString end;        // 如 "now" 或 RFC3339
        int limit;          // 返回条数
        QString logType;    // "stdout" 或 "syslog"
    };

    VLogsClient( QObject* parent = nullptr );

    void setCredentials( const QString& username, const QString& password );
    void setBaseUrl( const QString& url );

    // 发起异步查询请求
    void queryLogs( const QueryParams& params );

    // 取消当前请求
    void abort();

    bool isBusy() const;

  signals:
    void queryFinished( const QString& responseText );
    void queryFailed( const QString& errorMessage );

  private slots:
    void onReplyFinished( QNetworkReply* reply );

  private:
    QByteArray buildAuthHeader() const;
    QUrl buildEndpointUrl( const QString& logType ) const;

    QNetworkAccessManager* networkManager_;
    QNetworkReply* currentReply_;
    QString username_;
    QString password_;
    QString baseUrl_;
};

#endif
