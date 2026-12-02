#include "vlogsclient.h"

VLogsClient::VLogsClient( QObject* parent ) :
    QObject( parent ),
    networkManager_( new QNetworkAccessManager( this ) ),
    currentReply_( nullptr )
{
    connect( networkManager_, &QNetworkAccessManager::finished,
             this, &VLogsClient::onReplyFinished );
}

void VLogsClient::setCredentials( const QString& username, const QString& password )
{
    username_ = username;
    password_ = password;
}

void VLogsClient::setBaseUrl( const QString& url )
{
    baseUrl_ = url;
}

void VLogsClient::queryLogs( const QueryParams& params )
{
    if ( currentReply_ ) {
        currentReply_->abort();
        currentReply_ = nullptr;
    }

    QUrl url = buildEndpointUrl( params.logType );
    QNetworkRequest request( url );

    request.setHeader( QNetworkRequest::ContentTypeHeader,
                       "application/x-www-form-urlencoded" );
    request.setRawHeader( "Authorization", buildAuthHeader() );

    // 构造 POST body
    QUrlQuery postData;
    postData.addQueryItem( "query", params.query );
    postData.addQueryItem( "start", params.start );
    postData.addQueryItem( "end", params.end );
    postData.addQueryItem( "limit", QString::number( params.limit ) );

    currentReply_ = networkManager_->post( request,
                                            postData.query( QUrl::FullyEncoded ).toUtf8() );
}

void VLogsClient::abort()
{
    if ( currentReply_ ) {
        currentReply_->abort();
        currentReply_ = nullptr;
    }
}

bool VLogsClient::isBusy() const
{
    return currentReply_ != nullptr;
}

void VLogsClient::onReplyFinished( QNetworkReply* reply )
{
    // 无论是否当前请求，都先安排释放，避免 abort/重发时
    // 旧 reply 的 finished 异步派发导致对象泄漏。
    reply->deleteLater();

    if ( reply != currentReply_ )
        return;

    currentReply_ = nullptr;

    if ( reply->error() == QNetworkReply::OperationCanceledError )
        return;

    int statusCode = reply->attribute( QNetworkRequest::HttpStatusCodeAttribute ).toInt();

    if ( reply->error() != QNetworkReply::NoError ) {
        QString errorMsg;
        if ( statusCode == 401 || statusCode == 403 )
            errorMsg = QString( "认证失败，请检查用户名密码 (HTTP %1)" ).arg( statusCode );
        else
            errorMsg = "请求失败: " + reply->errorString();

        emit queryFailed( errorMsg );
    }
    else {
        QString responseText = QString::fromUtf8( reply->readAll() );
        emit queryFinished( responseText );
    }
}

QByteArray VLogsClient::buildAuthHeader() const
{
    QByteArray credentials = ( username_ + ":" + password_ ).toUtf8();
    return "Basic " + credentials.toBase64();
}

QUrl VLogsClient::buildEndpointUrl( const QString& logType ) const
{
    // stdout → /stdout/select/logsql/query
    // syslog → /syslog/select/logsql/query
    QString path = "/" + logType + "/select/logsql/query";
    return QUrl( baseUrl_ + path );
}
