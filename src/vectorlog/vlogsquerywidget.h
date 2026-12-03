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

    // 从配置刷新 k8sCluster 下拉框
    void refreshK8sClusters( const QStringList& clusters );

    // 设置忙碌状态（查询进行中）
    void setBusy( bool busy );

    // 显示错误信息
    void showError( const QString& message );
    void clearError();

  signals:
    // 用户点击查询
    void queryRequested( const VLogsService& service,
                         const QString& k8sCluster,
                         const QString& keyword,
                         const QString& exclude,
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
    QString selectedK8sCluster() const;
    // 解析 3 段式 recordId（分隔符支持 ':' / %3A / %25253A），
    // 第二段末 10 位为秒级时间戳；成功返回 true
    bool recordIdTime( qint64& epochSecs ) const;

    QComboBox*    k8sClusterCombo_;
    QComboBox*    serviceCombo_;
    QLineEdit*    keywordEdit_;
    QLineEdit*    excludeEdit_;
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
