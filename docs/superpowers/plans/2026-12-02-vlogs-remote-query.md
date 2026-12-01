# VictoriaLogs 远程查询功能 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 为 glogg 增加 VictoriaLogs 远程日志查询能力，用户可在查询栏输入关键词、选择服务和时间范围，查询结果以虚拟文件 Tab 展示。

**Architecture:** 采用临时文件桥接方案——API 响应写入临时文件后复用现有 LogData/CrawlerWidget 管线。新增 `src/vectorlog/` 目录包含 5 个类：VLogsConfig（配置持久化）、VLogsClient（HTTP 客户端）、VLogsQueryTask（流程协调）、VLogsQueryWidget（查询栏 UI）、VLogsQueryDialog（服务管理对话框）。

**Tech Stack:** C++11, Qt5 (Widgets + Network), qmake

**Spec:** `docs/superpowers/specs/2026-12-02-vlogs-remote-query-design.md`

---

## File Structure

| File | Responsibility |
|------|---------------|
| `src/vectorlog/vlogsconfig.h` | VLogsService 结构体 + VLogsConfig 类声明 |
| `src/vectorlog/vlogsconfig.cpp` | 配置持久化实现 (saveToStorage/retrieveFromStorage) |
| `src/vectorlog/vlogsclient.h` | VLogsClient 类声明（HTTP 请求） |
| `src/vectorlog/vlogsclient.cpp` | API 调用实现（构造请求、解析响应） |
| `src/vectorlog/vlogsquerytask.h` | VLogsQueryTask 类声明（查询协调） |
| `src/vectorlog/vlogsquerytask.cpp` | 查询流程实现（调 client→写文件→发信号） |
| `src/vectorlog/vlogsquerywidget.h` | 查询栏 Widget 声明 |
| `src/vectorlog/vlogsquerywidget.cpp` | 查询栏 UI 构建与交互逻辑 |
| `src/vectorlog/vlogsquerydialog.h` | 服务管理对话框声明 |
| `src/vectorlog/vlogsquerydialog.cpp` | 服务管理对话框逻辑 |
| `src/vectorlog/vlogsquerydialog.ui` | 服务管理对话框布局 |
| `src/mainwindow.h` (修改) | 新增查询栏成员、virtualFileMap_、openVirtualFile 方法 |
| `src/mainwindow.cpp` (修改) | 集成查询栏、菜单项、Tab 生命周期管理 |
| `src/optionsdialog.h` (修改) | 新增 setupVLogs Tab 方法 |
| `src/optionsdialog.cpp` (修改) | VictoriaLogs 设置页实现 |
| `src/optionsdialog.ui` (修改) | 新增 VictoriaLogs Tab 页布局 |
| `src/main.cpp` (修改) | 注册 VLogsConfig 为 Persistable |
| `glogg.pro` (修改) | 添加新文件到构建系统 |

---

### Task 1: 构建系统与目录结构

**Files:**
- Create: `src/vectorlog/` (directory)
- Modify: `glogg.pro`

- [ ] **Step 1: 创建 vectorlog 目录**

```bash
mkdir -p src/vectorlog
```

- [ ] **Step 2: 修改 glogg.pro 添加新文件**

在 `glogg.pro` 的 `SOURCES +=` 块末尾（`src/gloggapp.cpp \` 之后）添加：

```
    src/vectorlog/vlogsconfig.cpp \
    src/vectorlog/vlogsclient.cpp \
    src/vectorlog/vlogsquerytask.cpp \
    src/vectorlog/vlogsquerywidget.cpp \
    src/vectorlog/vlogsquerydialog.cpp \
```

在 `HEADERS +=` 块末尾（`src/gloggapp.h \` 之后）添加：

```
    src/vectorlog/vlogsconfig.h \
    src/vectorlog/vlogsclient.h \
    src/vectorlog/vlogsquerytask.h \
    src/vectorlog/vlogsquerywidget.h \
    src/vectorlog/vlogsquerydialog.h \
```

在 `FORMS +=` 部分添加：

```
FORMS += src/vectorlog/vlogsquerydialog.ui
```

- [ ] **Step 3: 提交**

```bash
git add src/vectorlog/ glogg.pro
git commit -m "build: add vectorlog directory and update glogg.pro"
```

---

### Task 2: VLogsConfig 数据模型与持久化

**Files:**
- Create: `src/vectorlog/vlogsconfig.h`
- Create: `src/vectorlog/vlogsconfig.cpp`

- [ ] **Step 1: 创建 vlogsconfig.h**

```cpp
#ifndef VLOGSCONFIG_H
#define VLOGSCONFIG_H

#include <QString>
#include <QList>
#include <QSettings>
#include <QMetaType>

#include "persistable.h"

// 单个服务配置
struct VLogsService {
    QString name;           // 服务显示名称
    QString logType;        // "stdout" 或 "syslog"

    // 通用参数
    QString k8sCluster;     // k8scluster 索引字段（可选）

    // Syslog 参数
    QString appName;        // app_name 索引字段

    // Stdout 参数
    QString podProject;     // pod_project 索引字段
    QString fields;         // 可选 fields 过滤，如 "_time, pod_name, _msg"
};

// VictoriaLogs 远程查询配置
class VLogsConfig : public Persistable {
  public:
    VLogsConfig();

    // 认证
    QString username() const { return username_; }
    void setUsername( const QString& username ) { username_ = username; }
    QString password() const { return password_; }
    void setPassword( const QString& password ) { password_ = password; }

    // 服务器地址
    QString baseUrl() const { return baseUrl_; }
    void setBaseUrl( const QString& url ) { baseUrl_ = url; }

    // 返回条数上限
    int limit() const { return limit_; }
    void setLimit( int limit ) { limit_ = limit; }

    // 服务列表
    const QList<VLogsService>& services() const { return services_; }
    void setServices( const QList<VLogsService>& services ) { services_ = services; }

    // Persistable 接口
    void saveToStorage( QSettings& settings ) const override;
    void retrieveFromStorage( QSettings& settings ) override;

  private:
    QString username_;
    QString password_;
    QString baseUrl_;
    int limit_;
    QList<VLogsService> services_;
};

Q_DECLARE_METATYPE(VLogsService)
Q_DECLARE_METATYPE(QList<VLogsService>)

#endif
```

- [ ] **Step 2: 创建 vlogsconfig.cpp**

```cpp
#include "vlogsconfig.h"

VLogsConfig::VLogsConfig() :
    baseUrl_( "https://vlogs-api.aispeech.com" ),
    limit_( 5000 )
{
}

void VLogsConfig::saveToStorage( QSettings& settings ) const
{
    settings.beginGroup( "vlogs" );
    settings.setValue( "username", username_ );
    settings.setValue( "password", password_ );
    settings.setValue( "baseUrl", baseUrl_ );
    settings.setValue( "limit", limit_ );
    settings.endGroup();

    settings.beginGroup( "vlogs/services" );
    settings.setValue( "size", services_.size() );
    for ( int i = 0; i < services_.size(); ++i ) {
        const VLogsService& s = services_.at( i );
        settings.setValue( QString( "%1/name" ).arg( i + 1 ), s.name );
        settings.setValue( QString( "%1/logType" ).arg( i + 1 ), s.logType );
        settings.setValue( QString( "%1/k8sCluster" ).arg( i + 1 ), s.k8sCluster );
        settings.setValue( QString( "%1/appName" ).arg( i + 1 ), s.appName );
        settings.setValue( QString( "%1/podProject" ).arg( i + 1 ), s.podProject );
        settings.setValue( QString( "%1/fields" ).arg( i + 1 ), s.fields );
    }
    settings.endGroup();
}

void VLogsConfig::retrieveFromStorage( QSettings& settings )
{
    settings.beginGroup( "vlogs" );
    username_ = settings.value( "username" ).toString();
    password_ = settings.value( "password" ).toString();
    baseUrl_ = settings.value( "baseUrl", "https://vlogs-api.aispeech.com" ).toString();
    limit_ = settings.value( "limit", 5000 ).toInt();
    settings.endGroup();

    services_.clear();
    settings.beginGroup( "vlogs/services" );
    int size = settings.value( "size", 0 ).toInt();
    for ( int i = 0; i < size; ++i ) {
        VLogsService s;
        s.name = settings.value( QString( "%1/name" ).arg( i + 1 ) ).toString();
        s.logType = settings.value( QString( "%1/logType" ).arg( i + 1 ) ).toString();
        s.k8sCluster = settings.value( QString( "%1/k8sCluster" ).arg( i + 1 ) ).toString();
        s.appName = settings.value( QString( "%1/appName" ).arg( i + 1 ) ).toString();
        s.podProject = settings.value( QString( "%1/podProject" ).arg( i + 1 ) ).toString();
        s.fields = settings.value( QString( "%1/fields" ).arg( i + 1 ) ).toString();
        services_.append( s );
    }
    settings.endGroup();
}
```

- [ ] **Step 3: 验证编译**

```bash
cd /Volumes/data/workspace/glogg && qmake && make -j4 2>&1 | head -50
```

- [ ] **Step 4: 提交**

```bash
git add src/vectorlog/vlogsconfig.h src/vectorlog/vlogsconfig.cpp
git commit -m "feat(vlogs): add VLogsConfig data model and persistence"
```

---

### Task 3: VLogsClient HTTP 客户端

**Files:**
- Create: `src/vectorlog/vlogsclient.h`
- Create: `src/vectorlog/vlogsclient.cpp`

- [ ] **Step 1: 创建 vlogsclient.h**

```cpp
#ifndef VLOGSCLIENT_H
#define VLOGSCLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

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
```

- [ ] **Step 2: 创建 vlogsclient.cpp**

```cpp
#include "vlogsclient.h"

#include <QAuthenticator>
#include <QEventLoop>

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
    if ( reply != currentReply_ )
        return;

    currentReply_ = nullptr;

    if ( reply->error() == QNetworkReply::OperationCanceledError ) {
        reply->deleteLater();
        return;
    }

    int statusCode = reply->attribute( QNetworkRequest::HttpStatusCodeAttribute ).toInt();

    if ( reply->error() != QNetworkReply::NoError ) {
        QString errorMsg;
        if ( statusCode == 401 || statusCode == 403 )
            errorMsg = "认证失败，请检查用户名密码 (HTTP " + QString::number( statusCode ) + ")";
        else
            errorMsg = "请求失败: " + reply->errorString();

        emit queryFailed( errorMsg );
    }
    else {
        QString responseText = QString::fromUtf8( reply->readAll() );
        emit queryFinished( responseText );
    }

    reply->deleteLater();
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
```

注意：需要在头部添加 `#include <QUrlQuery>`。

- [ ] **Step 3: 验证编译**

```bash
cd /Volumes/data/workspace/glogg && make -j4 2>&1 | head -50
```

- [ ] **Step 4: 提交**

```bash
git add src/vectorlog/vlogsclient.h src/vectorlog/vlogsclient.cpp
git commit -m "feat(vlogs): add VLogsClient HTTP API client"
```

---

### Task 4: VLogsQueryTask 查询协调器

**Files:**
- Create: `src/vectorlog/vlogsquerytask.h`
- Create: `src/vectorlog/vlogsquerytask.cpp`

- [ ] **Step 1: 创建 vlogsquerytask.h**

```cpp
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
                  const QString& keyword,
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
    QString buildQuery( const VLogsService& service, const QString& keyword ) const;
    QString generateTempPath() const;
    QString generateTabTitle( const VLogsService& service ) const;

    VLogsClient* client_;
    VLogsService currentService_;
};

#endif
```

- [ ] **Step 2: 创建 vlogsquerytask.cpp**

```cpp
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
    if ( responseText.trimmed().isEmpty() ) {
        // 空结果也写入文件，内容为提示
        QString tempPath = generateTempPath();
        QFile file( tempPath );
        if ( file.open( QIODevice::WriteOnly | QIODevice::Text ) ) {
            QTextStream out( &file );
            out << "查询无结果 (Query returned 0 lines)\n";
            file.close();
        }
        emit fileReady( tempPath, generateTabTitle( currentService_ ) );
    }
    else {
        QString tempPath = generateTempPath();
        QFile file( tempPath );
        if ( !file.open( QIODevice::WriteOnly | QIODevice::Text ) ) {
            emit queryFailed( "无法创建临时文件: " + tempPath );
            emit queryFinished();
            return;
        }
        QTextStream out( &file );
        out << responseText;
        file.close();

        emit fileReady( tempPath, generateTabTitle( currentService_ ) );
    }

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
```

- [ ] **Step 3: 验证编译**

```bash
cd /Volumes/data/workspace/glogg && make -j4 2>&1 | head -50
```

- [ ] **Step 4: 提交**

```bash
git add src/vectorlog/vlogsquerytask.h src/vectorlog/vlogsquerytask.cpp
git commit -m "feat(vlogs): add VLogsQueryTask coordinator with temp file management"
```

---

### Task 5: VLogsQueryWidget 查询栏 UI

**Files:**
- Create: `src/vectorlog/vlogsquerywidget.h`
- Create: `src/vectorlog/vlogsquerywidget.cpp`

- [ ] **Step 1: 创建 vlogsquerywidget.h**

```cpp
#ifndef VLOGSQUERYWIDGET_H
#define VLOGSQUERYWIDGET_H

#include <QWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QToolButton>
#include <QDateTimeEdit>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include "vlogsconfig.h"

class VLogsQueryWidget : public QWidget {
    Q_OBJECT

  public:
    VLogsQueryWidget( QWidget* parent = nullptr );

    // 从配置刷新服务下拉框
    void refreshServices( const QList<VLogsService>& services );

    // 设置忙碌状态（查询进行中）
    void setBusy( bool busy );

    // 显示错误信息
    void showError( const QString& message );
    void clearError();

  signals:
    // 用户点击查询
    void queryRequested( const VLogsService& service,
                         const QString& keyword,
                         const QString& start,
                         const QString& end );
    // 用户点击停止
    void abortRequested();

  private slots:
    void onQueryClicked();
    void onTimeRangeChanged( int index );
    void onKeywordReturnPressed();

  private:
    void setupUi();
    QString getStartTime() const;
    QString getEndTime() const;

    QComboBox*    serviceCombo_;
    QLineEdit*    keywordEdit_;
    QComboBox*    timeRangeCombo_;
    QToolButton*  queryButton_;
    QToolButton*  stopButton_;
    QLabel*       errorLabel_;

    // 自定义时间区域
    QWidget*       customTimeWidget_;
    QDateTimeEdit* startDateTime_;
    QDateTimeEdit* endDateTime_;

    // 当前服务列表（与 combo index 对应）
    QList<VLogsService> services_;
};

#endif
```

- [ ] **Step 2: 创建 vlogsquerywidget.cpp**

```cpp
#include "vlogsquerywidget.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

VLogsQueryWidget::VLogsQueryWidget( QWidget* parent ) :
    QWidget( parent )
{
    setupUi();
}

void VLogsQueryWidget::setupUi()
{
    auto* mainLayout = new QVBoxLayout( this );
    mainLayout->setContentsMargins( 4, 2, 4, 2 );
    mainLayout->setSpacing( 4 );

    // 第一行：主查询栏
    auto* queryLayout = new QHBoxLayout();
    queryLayout->setSpacing( 6 );

    queryLayout->addWidget( new QLabel( "服务:" ) );
    serviceCombo_ = new QComboBox();
    serviceCombo_->setMinimumWidth( 120 );
    queryLayout->addWidget( serviceCombo_ );

    queryLayout->addWidget( new QLabel( "关键词:" ) );
    keywordEdit_ = new QLineEdit();
    keywordEdit_->setPlaceholderText( "输入 recordId 等关键词..." );
    keywordEdit_->setMinimumWidth( 200 );
    queryLayout->addWidget( keywordEdit_ );

    queryLayout->addWidget( new QLabel( "时间:" ) );
    timeRangeCombo_ = new QComboBox();
    timeRangeCombo_->addItems( { "5m", "15m", "30m", "1h", "6h", "24h", "7d", "自定义..." } );
    queryLayout->addWidget( timeRangeCombo_ );

    queryButton_ = new QToolButton();
    queryButton_->setText( "查询" );
    queryLayout->addWidget( queryButton_ );

    stopButton_ = new QToolButton();
    stopButton_->setText( "停止" );
    stopButton_->setEnabled( false );
    queryLayout->addWidget( stopButton_ );

    queryLayout->addStretch();
    mainLayout->addLayout( queryLayout );

    // 第二行：自定义时间（默认隐藏）
    customTimeWidget_ = new QWidget();
    auto* customLayout = new QHBoxLayout( customTimeWidget_ );
    customLayout->setContentsMargins( 0, 0, 0, 0 );
    customLayout->setSpacing( 6 );

    customLayout->addWidget( new QLabel( "开始:" ) );
    startDateTime_ = new QDateTimeEdit( QDateTime::currentDateTime().addSecs( -3600 ) );
    startDateTime_->setDisplayFormat( "yyyy-MM-dd HH:mm" );
    startDateTime_->setCalendarPopup( true );
    customLayout->addWidget( startDateTime_ );

    customLayout->addWidget( new QLabel( "结束:" ) );
    endDateTime_ = new QDateTimeEdit( QDateTime::currentDateTime() );
    endDateTime_->setDisplayFormat( "yyyy-MM-dd HH:mm" );
    endDateTime_->setCalendarPopup( true );
    customLayout->addWidget( endDateTime_ );

    customLayout->addStretch();
    customTimeWidget_->setVisible( false );
    mainLayout->addWidget( customTimeWidget_ );

    // 第三行：错误信息（默认隐藏）
    errorLabel_ = new QLabel();
    errorLabel_->setStyleSheet( "color: red; font-weight: bold;" );
    errorLabel_->setVisible( false );
    mainLayout->addWidget( errorLabel_ );

    // 信号连接
    connect( queryButton_, &QToolButton::clicked,
             this, &VLogsQueryWidget::onQueryClicked );
    connect( stopButton_, &QToolButton::clicked,
             this, &VLogsQueryWidget::abortRequested );
    connect( keywordEdit_, &QLineEdit::returnPressed,
             this, &VLogsQueryWidget::onKeywordReturnPressed );
    connect( timeRangeCombo_, QOverload<int>::of( &QComboBox::currentIndexChanged ),
             this, &VLogsQueryWidget::onTimeRangeChanged );
}

void VLogsQueryWidget::refreshServices( const QList<VLogsService>& services )
{
    services_ = services;
    serviceCombo_->clear();
    for ( const auto& s : services ) {
        serviceCombo_->addItem( s.name + " (" + s.logType + ")" );
    }
    queryButton_->setEnabled( !services.isEmpty() );
}

void VLogsQueryWidget::setBusy( bool busy )
{
    queryButton_->setEnabled( !busy && !services_.isEmpty() );
    stopButton_->setEnabled( busy );
    keywordEdit_->setEnabled( !busy );
    serviceCombo_->setEnabled( !busy );
    timeRangeCombo_->setEnabled( !busy );
}

void VLogsQueryWidget::showError( const QString& message )
{
    errorLabel_->setText( message );
    errorLabel_->setVisible( true );
}

void VLogsQueryWidget::clearError()
{
    errorLabel_->setVisible( false );
}

void VLogsQueryWidget::onQueryClicked()
{
    int index = serviceCombo_->currentIndex();
    if ( index < 0 || index >= services_.size() )
        return;

    QString keyword = keywordEdit_->text().trimmed();
    if ( keyword.isEmpty() ) {
        showError( "请输入查询关键词" );
        return;
    }

    clearError();
    emit queryRequested( services_.at( index ), keyword,
                         getStartTime(), getEndTime() );
}

void VLogsQueryWidget::onTimeRangeChanged( int index )
{
    // 最后一项是"自定义..."
    customTimeWidget_->setVisible( index == timeRangeCombo_->count() - 1 );
}

void VLogsQueryWidget::onKeywordReturnPressed()
{
    if ( queryButton_->isEnabled() )
        onQueryClicked();
}

QString VLogsQueryWidget::getStartTime() const
{
    int index = timeRangeCombo_->currentIndex();
    if ( index == timeRangeCombo_->count() - 1 ) {
        // 自定义：RFC3339 格式
        return startDateTime_->dateTime().toUTC().toString( Qt::ISODate );
    }
    // 预设值直接作为相对时间
    return timeRangeCombo_->currentText();
}

QString VLogsQueryWidget::getEndTime() const
{
    int index = timeRangeCombo_->currentIndex();
    if ( index == timeRangeCombo_->count() - 1 ) {
        return endDateTime_->dateTime().toUTC().toString( Qt::ISODate );
    }
    return "now";
}
```

- [ ] **Step 3: 验证编译**

```bash
cd /Volumes/data/workspace/glogg && make -j4 2>&1 | head -50
```

- [ ] **Step 4: 提交**

```bash
git add src/vectorlog/vlogsquerywidget.h src/vectorlog/vlogsquerywidget.cpp
git commit -m "feat(vlogs): add VLogsQueryWidget query bar UI"
```

---

### Task 6: VLogsQueryDialog 服务管理对话框

**Files:**
- Create: `src/vectorlog/vlogsquerydialog.h`
- Create: `src/vectorlog/vlogsquerydialog.cpp`
- Create: `src/vectorlog/vlogsquerydialog.ui`

- [ ] **Step 1: 创建 vlogsquerydialog.ui**

```xml
<?xml version="1.0" encoding="UTF-8"?>
<ui version="4.0">
 <class>VLogsQueryDialog</class>
 <widget class="QDialog" name="VLogsQueryDialog">
  <property name="geometry">
   <rect><x>0</x><y>0</y><width>600</width><height>450</height></rect>
  </property>
  <property name="windowTitle">
   <string>服务管理</string>
  </property>
  <layout class="QVBoxLayout" name="mainLayout">
   <item>
    <widget class="QSplitter" name="splitter">
     <property name="orientation">
      <enum>Qt::Horizontal</enum>
     </property>
     <widget class="QWidget" name="listPanel">
      <layout class="QVBoxLayout" name="listLayout">
       <item>
        <widget class="QListWidget" name="serviceList"/>
       </item>
       <item>
        <layout class="QHBoxLayout" name="listButtons">
         <item>
          <widget class="QPushButton" name="addButton">
           <property name="text"><string>添加</string></property>
          </widget>
         </item>
         <item>
          <widget class="QPushButton" name="removeButton">
           <property name="text"><string>删除</string></property>
          </widget>
         </item>
        </layout>
       </item>
      </layout>
     </widget>
     <widget class="QWidget" name="detailPanel">
      <layout class="QFormLayout" name="detailLayout">
       <item row="0" column="0">
        <widget class="QLabel" name="nameLabel">
         <property name="text"><string>名称:</string></property>
        </widget>
       </item>
       <item row="0" column="1">
        <widget class="QLineEdit" name="nameEdit"/>
       </item>
       <item row="1" column="0">
        <widget class="QLabel" name="logTypeLabel">
         <property name="text"><string>日志类型:</string></property>
        </widget>
       </item>
       <item row="1" column="1">
        <widget class="QComboBox" name="logTypeCombo">
         <item><property name="text"><string>stdout</string></property></item>
         <item><property name="text"><string>syslog</string></property></item>
        </widget>
       </item>
       <item row="2" column="0">
        <widget class="QLabel" name="k8sClusterLabel">
         <property name="text"><string>k8sCluster:</string></property>
        </widget>
       </item>
       <item row="2" column="1">
        <widget class="QLineEdit" name="k8sClusterEdit"/>
       </item>
       <item row="3" column="0">
        <widget class="QLabel" name="appNameLabel">
         <property name="text"><string>app_name:</string></property>
        </widget>
       </item>
       <item row="3" column="1">
        <widget class="QLineEdit" name="appNameEdit"/>
       </item>
       <item row="4" column="0">
        <widget class="QLabel" name="podProjectLabel">
         <property name="text"><string>pod_project:</string></property>
        </widget>
       </item>
       <item row="4" column="1">
        <widget class="QLineEdit" name="podProjectEdit"/>
       </item>
       <item row="5" column="0">
        <widget class="QLabel" name="fieldsLabel">
         <property name="text"><string>fields:</string></property>
        </widget>
       </item>
       <item row="5" column="1">
        <widget class="QLineEdit" name="fieldsEdit">
         <property name="placeholderText"><string>_time, pod_name, _msg</string></property>
        </widget>
       </item>
      </layout>
     </widget>
    </widget>
   </item>
   <item>
    <widget class="QDialogButtonBox" name="buttonBox">
     <property name="standardButtons">
      <set>QDialogButtonBox::Ok|QDialogButtonBox::Cancel|QDialogButtonBox::Apply</set>
     </property>
    </widget>
   </item>
  </layout>
 </widget>
 <resources/>
 <connections/>
</ui>
```

- [ ] **Step 2: 创建 vlogsquerydialog.h**

```cpp
#ifndef VLOGSQUERYDIALOG_H
#define VLOGSQUERYDIALOG_H

#include <QDialog>
#include <QAbstractButton>

#include "vlogsconfig.h"
#include "ui_vlogsquerydialog.h"

class VLogsQueryDialog : public QDialog, public Ui::VLogsQueryDialog {
    Q_OBJECT

  public:
    VLogsQueryDialog( QWidget* parent = nullptr );

  signals:
    void servicesChanged();

  private slots:
    void onAddClicked();
    void onRemoveClicked();
    void onServiceSelected( int row );
    void onLogTypeChanged( int index );
    void onButtonBoxClicked( QAbstractButton* button );

  private:
    void loadFromConfig();
    void saveToConfig();
    void updateDetailPanel();
    void updateFieldVisibility();
    void populateList();

    QList<VLogsService> services_;
    int selectedRow_;
};

#endif
```

- [ ] **Step 3: 创建 vlogsquerydialog.cpp**

```cpp
#include "vlogsquerydialog.h"
#include "persistentinfo.h"

VLogsQueryDialog::VLogsQueryDialog( QWidget* parent ) :
    QDialog( parent ),
    selectedRow_( -1 )
{
    setupUi( this );

    loadFromConfig();
    populateList();
    updateFieldVisibility();

    connect( addButton, &QPushButton::clicked,
             this, &VLogsQueryDialog::onAddClicked );
    connect( removeButton, &QPushButton::clicked,
             this, &VLogsQueryDialog::onRemoveClicked );
    connect( serviceList, &QListWidget::currentRowChanged,
             this, &VLogsQueryDialog::onServiceSelected );
    connect( logTypeCombo, QOverload<int>::of( &QComboBox::currentIndexChanged ),
             this, &VLogsQueryDialog::onLogTypeChanged );
    connect( buttonBox, &QDialogButtonBox::clicked,
             this, &VLogsQueryDialog::onButtonBoxClicked );
}

void VLogsQueryDialog::loadFromConfig()
{
    GetPersistentInfo().retrieve( QString( "vlogsConfig" ) );
    auto config = Persistent<VLogsConfig>( "vlogsConfig" );
    services_ = config->services();
}

void VLogsQueryDialog::saveToConfig()
{
    auto config = Persistent<VLogsConfig>( "vlogsConfig" );
    config->setServices( services_ );
    GetPersistentInfo().save( QString( "vlogsConfig" ) );
    emit servicesChanged();
}

void VLogsQueryDialog::populateList()
{
    serviceList->clear();
    for ( const auto& s : services_ ) {
        serviceList->addItem( s.name + " (" + s.logType + ")" );
    }
    if ( !services_.isEmpty() ) {
        serviceList->setCurrentRow( 0 );
    }
}

void VLogsQueryDialog::onAddClicked()
{
    VLogsService newService;
    newService.name = "NewService";
    newService.logType = "stdout";
    services_.append( newService );
    populateList();
    serviceList->setCurrentRow( services_.size() - 1 );
}

void VLogsQueryDialog::onRemoveClicked()
{
    if ( selectedRow_ >= 0 && selectedRow_ < services_.size() ) {
        services_.removeAt( selectedRow_ );
        selectedRow_ = -1;
        populateList();
    }
}

void VLogsQueryDialog::onServiceSelected( int row )
{
    // 保存之前的选择
    if ( selectedRow_ >= 0 && selectedRow_ < services_.size() ) {
        services_[selectedRow_].name = nameEdit->text();
        services_[selectedRow_].logType = logTypeCombo->currentText();
        services_[selectedRow_].k8sCluster = k8sClusterEdit->text();
        services_[selectedRow_].appName = appNameEdit->text();
        services_[selectedRow_].podProject = podProjectEdit->text();
        services_[selectedRow_].fields = fieldsEdit->text();
    }

    selectedRow_ = row;
    updateDetailPanel();
}

void VLogsQueryDialog::onLogTypeChanged( int /*index*/ )
{
    updateFieldVisibility();
}

void VLogsQueryDialog::updateDetailPanel()
{
    if ( selectedRow_ >= 0 && selectedRow_ < services_.size() ) {
        const VLogsService& s = services_.at( selectedRow_ );
        nameEdit->setText( s.name );
        logTypeCombo->setCurrentText( s.logType );
        k8sClusterEdit->setText( s.k8sCluster );
        appNameEdit->setText( s.appName );
        podProjectEdit->setText( s.podProject );
        fieldsEdit->setText( s.fields );
        detailPanel->setEnabled( true );
    } else {
        nameEdit->clear();
        k8sClusterEdit->clear();
        appNameEdit->clear();
        podProjectEdit->clear();
        fieldsEdit->clear();
        detailPanel->setEnabled( false );
    }
    updateFieldVisibility();
}

void VLogsQueryDialog::updateFieldVisibility()
{
    QString logType = logTypeCombo->currentText();
    bool isStdout = ( logType == "stdout" );
    bool isSyslog = ( logType == "syslog" );

    // k8sCluster 通用，始终可见
    // appName 仅 syslog
    appNameLabel->setVisible( isSyslog );
    appNameEdit->setVisible( isSyslog );
    // podProject, fields 仅 stdout
    podProjectLabel->setVisible( isStdout );
    podProjectEdit->setVisible( isStdout );
    fieldsLabel->setVisible( isStdout );
    fieldsEdit->setVisible( isStdout );
}

void VLogsQueryDialog::onButtonBoxClicked( QAbstractButton* button )
{
    auto standardButton = buttonBox->standardButton( button );

    if ( standardButton == QDialogButtonBox::Ok ||
         standardButton == QDialogButtonBox::Apply ) {
        // 保存当前选中项
        if ( selectedRow_ >= 0 && selectedRow_ < services_.size() ) {
            services_[selectedRow_].name = nameEdit->text();
            services_[selectedRow_].logType = logTypeCombo->currentText();
            services_[selectedRow_].k8sCluster = k8sClusterEdit->text();
            services_[selectedRow_].appName = appNameEdit->text();
            services_[selectedRow_].podProject = podProjectEdit->text();
            services_[selectedRow_].fields = fieldsEdit->text();
        }
        saveToConfig();
        populateList();

        if ( standardButton == QDialogButtonBox::Ok )
            accept();
    }
    else if ( standardButton == QDialogButtonBox::Cancel ) {
        reject();
    }
}
```

- [ ] **Step 4: 验证编译**

```bash
cd /Volumes/data/workspace/glogg && make -j4 2>&1 | head -50
```

- [ ] **Step 5: 提交**

```bash
git add src/vectorlog/vlogsquerydialog.h src/vectorlog/vlogsquerydialog.cpp src/vectorlog/vlogsquerydialog.ui
git commit -m "feat(vlogs): add VLogsQueryDialog service management dialog"
```

---

### Task 7: MainWindow 集成

**Files:**
- Modify: `src/mainwindow.h`
- Modify: `src/mainwindow.cpp`

- [ ] **Step 1: 修改 mainwindow.h**

在 `#include "quickfindmux.h"` 之后添加：

```cpp
#include "vectorlog/vlogsquerywidget.h"
#include "vectorlog/vlogsquerytask.h"
#include "vectorlog/vlogsconfig.h"
```

在 `private slots:` 部分末尾添加：

```cpp
    // VictoriaLogs 远程查询
    void executeVLogsQuery( const VLogsService& service,
                            const QString& keyword,
                            const QString& start, const QString& end );
    void onVLogsFileReady( const QString& tempFilePath, const QString& tabTitle );
    void onVLogsQueryFailed( const QString& errorMessage );
    void onVLogsQueryStarted();
    void onVLogsQueryFinished();
    void manageVLogsServices();
```

在 `private:` 方法部分添加：

```cpp
    void setupVLogsQuery();
    void refreshVLogsServices();
```

在 `private:` 成员部分（`TabbedCrawlerWidget mainTabWidget_;` 之后）添加：

```cpp
    // VictoriaLogs 远程查询
    VLogsQueryWidget* vlogsQueryWidget_;
    VLogsQueryTask* vlogsQueryTask_;
    QHash<const ViewInterface*, QString> virtualFileMap_;
    QAction* manageServicesAction;
```

- [ ] **Step 2: 修改 mainwindow.cpp**

在 includes 部分添加：

```cpp
#include "vectorlog/vlogsquerywidget.h"
#include "vectorlog/vlogsquerytask.h"
#include "vectorlog/vlogsquerydialog.h"
#include "vectorlog/vlogsconfig.h"
#include "persistentinfo.h"
```

在 `MainWindow` 构造函数中，`createToolBars()` 之后调用：

```cpp
    setupVLogsQuery();
```

在 `createMenus()` 中的 `toolsMenu` 部分（`toolsMenu->addAction( optionsAction )` 之前）添加：

```cpp
    manageServicesAction = new QAction( "服务管理...", this );
    toolsMenu->addAction( manageServicesAction );
    toolsMenu->addSeparator();
    connect( manageServicesAction, &QAction::triggered,
             this, &MainWindow::manageVLogsServices );
```

在文件末尾添加以下方法实现：

```cpp
void MainWindow::setupVLogsQuery()
{
    vlogsQueryWidget_ = new VLogsQueryWidget( this );
    vlogsQueryTask_ = new VLogsQueryTask( this );

    // 将查询栏插入到工具栏下方
    // 使用 QMainWindow 的中心 widget 布局
    QWidget* central = centralWidget();
    if ( central ) {
        QVBoxLayout* layout = qobject_cast<QVBoxLayout*>( central->layout() );
        if ( layout ) {
            layout->insertWidget( 0, vlogsQueryWidget_ );
        }
    }

    // 刷新服务列表
    refreshVLogsServices();

    // 信号连接
    connect( vlogsQueryWidget_, &VLogsQueryWidget::queryRequested,
             this, &MainWindow::executeVLogsQuery );
    connect( vlogsQueryWidget_, &VLogsQueryWidget::abortRequested,
             vlogsQueryTask_, &VLogsQueryTask::abort );
    connect( vlogsQueryTask_, &VLogsQueryTask::fileReady,
             this, &MainWindow::onVLogsFileReady );
    connect( vlogsQueryTask_, &VLogsQueryTask::queryFailed,
             this, &MainWindow::onVLogsQueryFailed );
    connect( vlogsQueryTask_, &VLogsQueryTask::queryStarted,
             this, &MainWindow::onVLogsQueryStarted );
    connect( vlogsQueryTask_, &VLogsQueryTask::queryFinished,
             this, &MainWindow::onVLogsQueryFinished );
}

void MainWindow::refreshVLogsServices()
{
    GetPersistentInfo().retrieve( QString( "vlogsConfig" ) );
    auto config = Persistent<VLogsConfig>( "vlogsConfig" );
    vlogsQueryWidget_->refreshServices( config->services() );
}

void MainWindow::executeVLogsQuery( const VLogsService& service,
                                     const QString& keyword,
                                     const QString& start,
                                     const QString& end )
{
    GetPersistentInfo().retrieve( QString( "vlogsConfig" ) );
    auto config = Persistent<VLogsConfig>( "vlogsConfig" );
    vlogsQueryTask_->execute( service, keyword, start, end, *config );
}

void MainWindow::onVLogsFileReady( const QString& tempFilePath, const QString& tabTitle )
{
    try {
        CrawlerWidget* crawler_widget = dynamic_cast<CrawlerWidget*>(
            session_->open( tempFilePath.toStdString(),
                []() { return new CrawlerWidget(); } ) );

        int index = mainTabWidget_.addTab( crawler_widget, tabTitle );
        mainTabWidget_.setCurrentIndex( index );

        // 记录临时文件映射
        virtualFileMap_.insert( dynamic_cast<ViewInterface*>( crawler_widget ), tempFilePath );

        // 连接 signal mux
        signalMux_.setCurrentObject( crawler_widget );
    }
    catch ( FileUnreadableErr& ) {
        vlogsQueryWidget_->showError( "无法打开查询结果文件" );
    }
}

void MainWindow::onVLogsQueryFailed( const QString& errorMessage )
{
    vlogsQueryWidget_->showError( errorMessage );
}

void MainWindow::onVLogsQueryStarted()
{
    vlogsQueryWidget_->clearError();
    vlogsQueryWidget_->setBusy( true );
}

void MainWindow::onVLogsQueryFinished()
{
    vlogsQueryWidget_->setBusy( false );
}

void MainWindow::manageVLogsServices()
{
    VLogsQueryDialog dialog( this );
    connect( &dialog, &VLogsQueryDialog::servicesChanged,
             this, &MainWindow::refreshVLogsServices );
    dialog.exec();
    refreshVLogsServices();
}
```

修改现有的 `MainWindow::closeTab( int index )` 方法，在关闭 Tab 逻辑中增加临时文件清理：

```cpp
void MainWindow::closeTab( int index )
{
    // 清理远程查询临时文件
    QWidget* widget = mainTabWidget_.widget( index );
    ViewInterface* view = dynamic_cast<ViewInterface*>( widget );
    if ( view && virtualFileMap_.contains( view ) ) {
        QFile::remove( virtualFileMap_.value( view ) );
        virtualFileMap_.remove( view );
    }

    // ... 现有关闭逻辑继续
}
```

修改 `MainWindow::closeEvent()` 在退出时清理所有临时文件：

```cpp
void MainWindow::closeEvent( QCloseEvent* event )
{
    // 清理所有远程查询临时文件
    for ( const QString& path : virtualFileMap_ ) {
        QFile::remove( path );
    }
    virtualFileMap_.clear();

    // ... 现有逻辑继续
}
```

修改 `Session::save()` 调用处，过滤掉远程查询视图（在 `writeSettings()` 中构建 view_list 时跳过 `virtualFileMap_` 中的视图）。

- [ ] **Step 3: 验证编译**

```bash
cd /Volumes/data/workspace/glogg && make -j4 2>&1 | head -50
```

- [ ] **Step 4: 提交**

```bash
git add src/mainwindow.h src/mainwindow.cpp
git commit -m "feat(vlogs): integrate query bar and tab management into MainWindow"
```

---

### Task 8: OptionsDialog 增加 VictoriaLogs 设置页

**Files:**
- Modify: `src/optionsdialog.ui`
- Modify: `src/optionsdialog.h`
- Modify: `src/optionsdialog.cpp`

- [ ] **Step 1: 修改 optionsdialog.ui**

在 `</widget>` (advanced_tab 结束) 和 `</widget>` (tabWidget 结束) 之间插入新的 Tab 页：

```xml
     <widget class="QWidget" name="vlogs_tab">
      <attribute name="title">
       <string>VictoriaLogs</string>
      </attribute>
      <layout class="QVBoxLayout" name="verticalLayout_vlogs">
       <item>
        <widget class="QGroupBox" name="vlogsAuthBox">
         <property name="title">
          <string>认证</string>
         </property>
         <layout class="QFormLayout" name="formLayout_vlogs_auth">
          <item row="0" column="0">
           <widget class="QLabel" name="vlogsUsernameLabel">
            <property name="text"><string>用户名:</string></property>
           </widget>
          </item>
          <item row="0" column="1">
           <widget class="QLineEdit" name="vlogsUsernameEdit"/>
          </item>
          <item row="1" column="0">
           <widget class="QLabel" name="vlogsPasswordLabel">
            <property name="text"><string>密码:</string></property>
           </widget>
          </item>
          <item row="1" column="1">
           <widget class="QLineEdit" name="vlogsPasswordEdit">
            <property name="echoMode"><enum>QLineEdit::Password</enum></property>
           </widget>
          </item>
         </layout>
        </widget>
       </item>
       <item>
        <widget class="QGroupBox" name="vlogsServerBox">
         <property name="title">
          <string>服务器</string>
         </property>
         <layout class="QFormLayout" name="formLayout_vlogs_server">
          <item row="0" column="0">
           <widget class="QLabel" name="vlogsBaseUrlLabel">
            <property name="text"><string>地址:</string></property>
           </widget>
          </item>
          <item row="0" column="1">
           <widget class="QLineEdit" name="vlogsBaseUrlEdit"/>
          </item>
          <item row="1" column="0">
           <widget class="QLabel" name="vlogsLimitLabel">
            <property name="text"><string>返回条数上限:</string></property>
           </widget>
          </item>
          <item row="1" column="1">
           <widget class="QSpinBox" name="vlogsLimitSpin">
            <property name="minimum"><number>1</number></property>
            <property name="maximum"><number>100000</number></property>
            <property name="value"><number>5000</number></property>
           </widget>
          </item>
         </layout>
        </widget>
       </item>
       <item>
        <spacer name="verticalSpacer_vlogs">
         <property name="orientation"><enum>Qt::Vertical</enum></property>
         <property name="sizeHint" stdset="0">
          <size><width>20</width><height>40</height></size>
         </property>
        </spacer>
       </item>
      </layout>
     </widget>
```

- [ ] **Step 2: 修改 optionsdialog.h**

在 `private:` 方法部分添加：

```cpp
    void setupVLogs();
```

- [ ] **Step 3: 修改 optionsdialog.cpp**

添加 include：

```cpp
#include "vectorlog/vlogsconfig.h"
#include "persistentinfo.h"
```

在 `setupTabs()` 或构造函数末尾调用：

```cpp
    setupVLogs();
```

实现 `setupVLogs()`：

```cpp
void OptionsDialog::setupVLogs()
{
    GetPersistentInfo().retrieve( QString( "vlogsConfig" ) );
    auto config = Persistent<VLogsConfig>( "vlogsConfig" );

    vlogsUsernameEdit->setText( config->username() );
    vlogsPasswordEdit->setText( config->password() );
    vlogsBaseUrlEdit->setText( config->baseUrl() );
    vlogsLimitSpin->setValue( config->limit() );
}
```

在 `updateConfigFromDialog()` 末尾添加 VLogs 配置保存：

```cpp
    // VictoriaLogs 配置
    {
        auto config = Persistent<VLogsConfig>( "vlogsConfig" );
        config->setUsername( vlogsUsernameEdit->text() );
        config->setPassword( vlogsPasswordEdit->text() );
        config->setBaseUrl( vlogsBaseUrlEdit->text() );
        config->setLimit( vlogsLimitSpin->value() );
        GetPersistentInfo().save( QString( "vlogsConfig" ) );
    }
```

- [ ] **Step 4: 验证编译**

```bash
cd /Volumes/data/workspace/glogg && make -j4 2>&1 | head -50
```

- [ ] **Step 5: 提交**

```bash
git add src/optionsdialog.ui src/optionsdialog.h src/optionsdialog.cpp
git commit -m "feat(vlogs): add VictoriaLogs settings tab to OptionsDialog"
```

---

### Task 9: main.cpp 配置注册

**Files:**
- Modify: `src/main.cpp`

- [ ] **Step 1: 添加 include**

在 `#include "savedsearches.h"` 之后添加：

```cpp
#include "vectorlog/vlogsconfig.h"
```

- [ ] **Step 2: 注册 VLogsConfig**

在现有的 `registerPersistable` 序列末尾（`RecentFiles` 注册之后）添加：

```cpp
    GetPersistentInfo().registerPersistable(
            std::make_shared<VLogsConfig>(), QString( "vlogsConfig" ) );
```

- [ ] **Step 3: 验证编译**

```bash
cd /Volumes/data/workspace/glogg && make -j4 2>&1 | head -50
```

- [ ] **Step 4: 提交**

```bash
git add src/main.cpp
git commit -m "feat(vlogs): register VLogsConfig in application startup"
```

---

### Task 10: 集成测试与修复

- [ ] **Step 1: 完整编译验证**

```bash
cd /Volumes/data/workspace/glogg && qmake && make clean && make -j4
```

确保零编译错误。

- [ ] **Step 2: 运行验证**

启动应用，检查：
1. 查询栏是否显示在工具栏下方
2. Tools 菜单是否有"服务管理..."选项
3. Options 对话框是否有"VictoriaLogs" Tab
4. 添加服务配置后查询栏下拉框是否刷新
5. 输入关键词点击查询（可先配一个测试服务）
6. Tab 关闭时临时文件是否被清理

- [ ] **Step 3: 修复问题并提交**

```bash
git add -A
git commit -m "fix(vlogs): integration fixes"
```
