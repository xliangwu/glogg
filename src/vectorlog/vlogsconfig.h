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

    // k8sCluster 候选列表（逗号分隔字符串）
    QString k8sClusters() const { return k8sClusters_; }
    void setK8sClusters( const QString& clusters ) { k8sClusters_ = clusters; }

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
    QString k8sClusters_;
    QList<VLogsService> services_;
};

Q_DECLARE_METATYPE(VLogsService)
Q_DECLARE_METATYPE(QList<VLogsService>)

#endif
