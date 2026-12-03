#include "vlogsquerytask.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QJsonParseError>
#include <QRegularExpression>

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
                               const QString& k8sCluster,
                               const QString& keyword,
                               const QString& exclude,
                               const QString& start,
                               const QString& end,
                               const VLogsConfig& config )
{
    currentService_ = service;

    client_->setCredentials( config.username(), config.password() );
    client_->setBaseUrl( config.baseUrl() );

    VLogsClient::QueryParams params;
    params.query = buildQuery( service, keyword, exclude, k8sCluster );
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
        out << extractMessages( responseText );
    }
    file.close();

    emit fileReady( tempPath, generateTabTitle( currentService_ ) );
    emit queryFinished();
}

// 从单个 JSON 值（对象）中提取 _msg 字段，失败返回 null QString
static QString msgFromValue( const QJsonValue& value )
{
    if ( !value.isObject() )
        return QString();
    const QJsonObject obj = value.toObject();
    if ( !obj.contains( "_msg" ) )
        return QString();
    return obj.value( "_msg" ).toString();
}

QString VLogsQueryTask::extractMessages( const QString& responseText ) const
{
    QStringList messages;

    // 优先尝试整体解析为 JSON 数组
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson( responseText.toUtf8(), &err );
    if ( err.error == QJsonParseError::NoError && doc.isArray() ) {
        const QJsonArray arr = doc.array();
        for ( const auto& v : arr ) {
            const QString msg = msgFromValue( v );
            if ( !msg.isNull() )
                messages << msg;
        }
        if ( !messages.isEmpty() )
            return messages.join( "\n" ) + "\n";
    }

    // 否则按行解析 NDJSON（每行一个 JSON 对象）
    const QStringList rawLines = responseText.split( '\n', QString::SkipEmptyParts );
    for ( const QString& raw : rawLines ) {
        const QString trimmed = raw.trimmed();
        if ( trimmed.isEmpty() )
            continue;

        QString msg = msgFromValue( QJsonDocument::fromJson( trimmed.toUtf8() ).object() );
        // 解析失败或无 _msg 时回退为原始行
        messages << ( msg.isNull() ? trimmed : msg );
    }

    if ( messages.isEmpty() )
        return QStringLiteral( "查询无结果 (Query returned 0 lines)\n" );

    return messages.join( "\n" ) + "\n";
}

void VLogsQueryTask::onQueryFailed( const QString& errorMessage )
{
    emit queryFailed( errorMessage );
    emit queryFinished();
}

// 转义 LogsQL 双引号字符串中的特殊字符（反斜杠与双引号），
// 避免用户输入含 '"' 时破坏查询语法导致 400。
static QString escapeLogsQL( const QString& in )
{
    QString s = in;
    s.replace( "\\", "\\\\" );
    s.replace( "\"", "\\\"" );
    return s;
}

QString VLogsQueryTask::buildQuery( const VLogsService& service,
                                     const QString& keyword,
                                     const QString& exclude,
                                     const QString& k8sCluster ) const
{
    // 构造 {} 内的过滤条件，k8scluster 置前（与官方示例顺序一致）
    QStringList filters;
    if ( !k8sCluster.isEmpty() )
        filters << QString( "k8scluster=\"%1\"" ).arg( k8sCluster );

    if ( service.logType == "syslog" ) {
        filters << QString( "app_name=\"%1\"" ).arg( service.appName );
    }
    else { // stdout
        filters << QString( "pod_project=\"%1\"" ).arg( service.podProject );
    }

    QString filter = filters.join( ", " );

    // 正确语法：{filter} AND "kw" [-"excl" ...] | fields _time, _msg | sort by (_time)
    QString query = QString( "{%1} AND \"%2\"" ).arg( filter, escapeLogsQL( keyword ) );

    const QString excludeClause = buildExcludeClause( exclude );
    if ( !excludeClause.isEmpty() )
        query += " " + excludeClause;

    query += " | fields _time, _msg | sort by (_time)";
    return query;
}

QString VLogsQueryTask::buildExcludeClause( const QString& exclude ) const
{
    const QString text = exclude.trimmed();
    if ( text.isEmpty() )
        return QString();

    // 按「双引号短语」或「空白分隔的裸词」切分，每个片段前加 '-'。
    // 例如输入："hello world" "test123"  →  -"hello world" -"test123"
    QStringList clauses;
    static const QRegularExpression re( R"("[^"]*"|\S+)" );
    QRegularExpressionMatchIterator it = re.globalMatch( text );
    while ( it.hasNext() ) {
        const QString token = it.next().captured();
        if ( !token.isEmpty() )
            clauses << "-" + token;
    }
    return clauses.join( " " );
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
