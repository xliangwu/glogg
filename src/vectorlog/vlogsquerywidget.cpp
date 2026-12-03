#include "vlogsquerywidget.h"

#include <QFontMetrics>

VLogsQueryWidget::VLogsQueryWidget( QWidget* parent ) :
    QWidget( parent )
{
    setupUi();
}

void VLogsQueryWidget::setupUi()
{
    // 整体样式：浅背景 + 底部边框，与下方 Tab 内容区形成视觉分隔；
    // 同时对查询/停止按钮上色以区分主次操作。
    setObjectName( QStringLiteral( "vlogsQueryBar" ) );
    setStyleSheet( QStringLiteral(
        "#vlogsQueryBar {"
        "  background-color: #f6f7f9;"
        "  border-bottom: 1px solid #c8ccd2;"
        "}"
        "#vlogsQueryBar QLabel { color: #3c4043; }"
        "QToolButton#vlogsQueryButton {"
        "  background-color: #1a73e8; color: white;"
        "  border: 1px solid #1666cc; border-radius: 3px;"
        "  padding: 4px 14px; font-weight: bold;"
        "}"
        "QToolButton#vlogsQueryButton:hover  { background-color: #2b81eb; }"
        "QToolButton#vlogsQueryButton:pressed{ background-color: #1666cc; }"
        "QToolButton#vlogsQueryButton:disabled {"
        "  background-color: #d5d9de; border-color: #b6bbc2; color: #80868b;"
        "}"
        "QToolButton#vlogsStopButton {"
        "  background-color: #e74c3c; color: white;"
        "  border: 1px solid #c0392b; border-radius: 3px;"
        "  padding: 4px 14px;"
        "}"
        "QToolButton#vlogsStopButton:hover   { background-color: #ec6a5c; }"
        "QToolButton#vlogsStopButton:pressed { background-color: #c0392b; }"
        "QToolButton#vlogsStopButton:disabled {"
        "  background-color: #d5d9de; border-color: #b6bbc2; color: #80868b;"
        "}" ) );

    auto* mainLayout = new QVBoxLayout( this );
    mainLayout->setContentsMargins( 8, 6, 8, 6 );
    mainLayout->setSpacing( 4 );

    // 关键词/排除输入框上限：约能容纳 100 个字符（依据当前字体度量）
    const QFontMetrics fm( font() );
    const int editMaxWidth = fm.horizontalAdvance( QString( 100, QLatin1Char( 'x' ) ) ) + 12;

    // 第一行：高频主操作（集群/服务/关键词/按钮）
    auto* row1 = new QHBoxLayout();
    row1->setSpacing( 6 );

    row1->addWidget( new QLabel( "k8sCluster:" ) );
    k8sClusterCombo_ = new QComboBox();
    k8sClusterCombo_->setMinimumWidth( 100 );
    row1->addWidget( k8sClusterCombo_ );

    row1->addWidget( new QLabel( "服务:" ) );
    serviceCombo_ = new QComboBox();
    serviceCombo_->setMinimumWidth( 140 );
    row1->addWidget( serviceCombo_ );

    row1->addWidget( new QLabel( "关键词:" ) );
    keywordEdit_ = new QLineEdit();
    keywordEdit_->setPlaceholderText( "输入 recordId 等关键词..." );
    keywordEdit_->setMinimumWidth( 220 );
    keywordEdit_->setMaximumWidth( editMaxWidth );
    row1->addWidget( keywordEdit_ );

    queryButton_ = new QToolButton();
    queryButton_->setObjectName( QStringLiteral( "vlogsQueryButton" ) );
    queryButton_->setText( "查询" );
    row1->addWidget( queryButton_ );

    stopButton_ = new QToolButton();
    stopButton_->setObjectName( QStringLiteral( "vlogsStopButton" ) );
    stopButton_->setText( "停止" );
    stopButton_->setEnabled( false );
    row1->addWidget( stopButton_ );

    row1->addStretch();
    mainLayout->addLayout( row1 );

    // 第二行：辅助条件（排除/时间，自定义时间内联展示）
    auto* row2 = new QHBoxLayout();
    row2->setSpacing( 6 );

    row2->addWidget( new QLabel( "排除:" ) );
    excludeEdit_ = new QLineEdit();
    excludeEdit_->setPlaceholderText( QStringLiteral( "如 \"hello world\" \"test123\"" ) );
    excludeEdit_->setToolTip( QStringLiteral(
            "排除包含这些词/短语的结果，多个用空格分隔，含空格的短语用双引号包裹" ) );
    excludeEdit_->setMinimumWidth( 200 );
    excludeEdit_->setMaximumWidth( editMaxWidth );
    row2->addWidget( excludeEdit_ );

    row2->addWidget( new QLabel( "时间:" ) );
    timeRangeCombo_ = new QComboBox();
    timeRangeCombo_->addItems( { "10m", "30m", "1h", "6h", "12h", "24h", "2d", "自定义..." } );
    row2->addWidget( timeRangeCombo_ );

    // 自定义时间内联控件（默认隐藏）
    customTimeStartLabel_ = new QLabel( "开始:" );
    startDateTime_ = new QDateTimeEdit( QDateTime::currentDateTime().addSecs( -3600 ) );
    startDateTime_->setDisplayFormat( "yyyy-MM-dd HH:mm" );
    startDateTime_->setCalendarPopup( true );
    customTimeEndLabel_ = new QLabel( "结束:" );
    endDateTime_ = new QDateTimeEdit( QDateTime::currentDateTime() );
    endDateTime_->setDisplayFormat( "yyyy-MM-dd HH:mm" );
    endDateTime_->setCalendarPopup( true );
    row2->addWidget( customTimeStartLabel_ );
    row2->addWidget( startDateTime_ );
    row2->addWidget( customTimeEndLabel_ );
    row2->addWidget( endDateTime_ );
    setCustomTimeVisible( false );

    row2->addStretch();
    mainLayout->addLayout( row2 );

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
             this, &VLogsQueryWidget::onQueryReturnPressed );
    connect( excludeEdit_, &QLineEdit::returnPressed,
             this, &VLogsQueryWidget::onQueryReturnPressed );
    connect( timeRangeCombo_, QOverload<int>::of( &QComboBox::currentIndexChanged ),
             this, &VLogsQueryWidget::onTimeRangeChanged );
}

void VLogsQueryWidget::setCustomTimeVisible( bool visible )
{
    customTimeStartLabel_->setVisible( visible );
    startDateTime_->setVisible( visible );
    customTimeEndLabel_->setVisible( visible );
    endDateTime_->setVisible( visible );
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

void VLogsQueryWidget::refreshK8sClusters( const QStringList& clusters )
{
    // 保留当前选择
    QString previous = selectedK8sCluster();

    k8sClusterCombo_->clear();
    // 第一项表示不限制（默认不选）
    k8sClusterCombo_->addItem( "(不限)" );
    for ( const auto& c : clusters ) {
        QString trimmed = c.trimmed();
        if ( !trimmed.isEmpty() )
            k8sClusterCombo_->addItem( trimmed );
    }

    // 恢复之前的选择
    int idx = k8sClusterCombo_->findText( previous );
    k8sClusterCombo_->setCurrentIndex( idx >= 0 ? idx : 0 );
}

QString VLogsQueryWidget::selectedK8sCluster() const
{
    // 第一项 "(不限)" 表示未选择
    if ( k8sClusterCombo_->currentIndex() <= 0 )
        return QString();
    return k8sClusterCombo_->currentText();
}

void VLogsQueryWidget::setBusy( bool busy )
{
    queryButton_->setEnabled( !busy && !services_.isEmpty() );
    stopButton_->setEnabled( busy );
    keywordEdit_->setEnabled( !busy );
    excludeEdit_->setEnabled( !busy );
    k8sClusterCombo_->setEnabled( !busy );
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

    // 3 段式 recordId：自动定位时间（前后各 10 分钟），无需手动选择
    qint64 secs = 0;
    if ( recordIdTime( secs ) ) {
        timeRangeCombo_->setCurrentIndex( timeRangeCombo_->count() - 1 );
        startDateTime_->setDateTime( QDateTime::fromSecsSinceEpoch( secs - 600 ) );
        endDateTime_->setDateTime( QDateTime::fromSecsSinceEpoch( secs + 600 ) );
    }

    emit queryRequested( services_.at( index ), selectedK8sCluster(), keyword,
                         excludeEdit_->text().trimmed(),
                         getStartTime(), getEndTime() );
}

void VLogsQueryWidget::onTimeRangeChanged( int index )
{
    // 最后一项是“自定义...”
    setCustomTimeVisible( index == timeRangeCombo_->count() - 1 );
}

void VLogsQueryWidget::onQueryReturnPressed()
{
    if ( queryButton_->isEnabled() )
        onQueryClicked();
}

bool VLogsQueryWidget::recordIdTime( qint64& epochSecs ) const
{
    const QString text = keywordEdit_->text().trimmed();

    // 支持多种分隔符：URL 编码的 %25253A、%3A，以及原始的 ':'。
    // 按从长到短依次尝试，取第一个能切成 3 段的分隔符，
    // 避免短分隔符作为长分隔符子串造成误匹配。
    static const QStringList separators = { "%25253A", "%3A", ":" };

    QStringList parts;
    for ( const QString& sep : separators ) {
        const QStringList candidate = text.split( sep );
        if ( candidate.size() == 3 ) {
            parts = candidate;
            break;
        }
    }
    if ( parts.size() != 3 )
        return false;

    const QString seg = parts.at( 1 );
    if ( seg.length() < 10 )
        return false;

    bool ok = false;
    const qint64 v = seg.right( 10 ).toLongLong( &ok, 10 );
    if ( !ok || v <= 0 )
        return false;

    epochSecs = v;
    return true;
}

QString VLogsQueryWidget::getStartTime() const
{
    qint64 secs = 0;
    if ( recordIdTime( secs ) )
        return QDateTime::fromSecsSinceEpoch( secs - 600 )
                   .toUTC().toString( Qt::ISODate );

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
    qint64 secs = 0;
    if ( recordIdTime( secs ) )
        return QDateTime::fromSecsSinceEpoch( secs + 600 )
                   .toUTC().toString( Qt::ISODate );

    int index = timeRangeCombo_->currentIndex();
    if ( index == timeRangeCombo_->count() - 1 ) {
        return endDateTime_->dateTime().toUTC().toString( Qt::ISODate );
    }
    return "now";
}
