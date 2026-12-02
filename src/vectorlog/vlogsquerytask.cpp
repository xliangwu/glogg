#include "vlogsquerytask.h"

VLogsQueryTask::VLogsQueryTask( QObject* parent ) :
    QObject( parent ),
    client_( new VLogsClient( this ) )
{
    connect( client_, &VLogsClient::queryFinished,
             this, &VLogsQueryTask::onQueryFinished );
    connect( client_, &VLogsClient::queryFailed,
             this, &VLogsQueryTask::onQueryFailed );
}

void VLogsQueryTask::execute( const VLogsService& service,
                               const QString& keyword,
                               const QString& start,
                               const QString& end,
                               const VLogsConfig& config )
{
    currentService_ = service;

    client_->setCredentials( config.username(), config.password() );
    client_->setBaseUrl( config.baseUrl() );

    VLogsClient::QueryParams params;
    params.query = buildQuery( service, keyword );
    params.start = start;
    params.end = end;
    params.limit = config.limit();
    params.logType = service.logType;

    emit queryStarted();
    client_->queryLogs( params );
}

void VLogsQueryTask::abort()
{
    client_->abort();
    emit queryFinished();
}

bool VLogsQueryTask::isBusy() const
{
    return client_->isBusy();
}

void VLogsQueryTask::onQueryFinished( const QString& responseText )
{
    QString tempPath = generateTempPath();
    QFile file( tempPath );

    if ( !file.open( QIODevice::WriteOnly | QIODevice::Text ) ) {
        emit queryFailed( "无法创建临时文件: " + tempPath );
        emit queryFinished();
        return;
    }

    QTextStream out( &file );
    out.setCodec( "UTF-8" );
    if ( responseText.trimmed().isEmpty() ) {
        out << QStringLiteral( "查询无结果 (Query returned 0 lines)\n" );
    }
    else {
        out << responseText;
    }
    file.close();

    emit fileReady( tempPath, generateTabTitle( currentService_ ) );
    emit queryFinished();
}

void VLogsQueryTask::onQueryFailed( const QString& errorMessage )
{
    emit queryFailed( errorMessage );
    emit queryFinished();
}

QString VLogsQueryTask::buildQuery( const VLogsService& service,
                                     const QString& keyword ) const
{
    QString query;

    if ( service.logType == "syslog" ) {
        if ( service.k8sCluster.isEmpty() ) {
            query = QString( "{app_name=\"%1\"} AND %2" )
                        .arg( service.appName, keyword );
        } else {
            query = QString( "{app_name=\"%1\", k8scluster=\"%2\"} AND %3" )
                        .arg( service.appName, service.k8sCluster, keyword );
        }
    }
    else { // stdout
        query = QString( "{k8scluster=\"%1\", pod_project=\"%2\"} AND \"%3\"" )
                    .arg( service.k8sCluster, service.podProject, keyword );

        if ( !service.fields.isEmpty() ) {
            query += " | fields " + service.fields;
        }
    }

    return query;
}

QString VLogsQueryTask::generateTempPath() const
{
    return QDir::tempPath() + "/glogg_vlogs_" +
           QString::number( QDateTime::currentMSecsSinceEpoch() ) + ".log";
}

QString VLogsQueryTask::generateTabTitle( const VLogsService& service ) const
{
    return QString( "[VLogs] %1 %2" )
               .arg( service.name,
                     QDateTime::currentDateTime().toString( "MM-dd HH:mm" ) );
}
