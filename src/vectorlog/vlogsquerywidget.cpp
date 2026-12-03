#include "vlogsquerywidget.h"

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

    queryLayout->addWidget( new QLabel( "k8sCluster:" ) );
    k8sClusterCombo_ = new QComboBox();
    k8sClusterCombo_->setMinimumWidth( 100 );
    queryLayout->addWidget( k8sClusterCombo_ );

    queryLayout->addWidget( new QLabel( "服务:" ) );
    serviceCombo_ = new QComboBox();
    serviceCombo_->setMinimumWidth( 120 );
    queryLayout->addWidget( serviceCombo_ );

    queryLayout->addWidget( new QLabel( "关键词:" ) );
    keywordEdit_ = new QLineEdit();
    keywordEdit_->setPlaceholderText( "输入 recordId 等关键词..." );
    keywordEdit_->setMinimumWidth( 200 );
    queryLayout->addWidget( keywordEdit_ );

    queryLayout->addWidget( new QLabel( "排除:" ) );
    excludeEdit_ = new QLineEdit();
    excludeEdit_->setPlaceholderText( QStringLiteral( "如 \"hello world\" \"test123\"" ) );
    excludeEdit_->setToolTip( QStringLiteral(
            "排除包含这些词/短语的结果，多个用空格分隔，含空格的短语用双引号包裹" ) );
    excludeEdit_->setMinimumWidth( 160 );
    queryLayout->addWidget( excludeEdit_ );

    queryLayout->addWidget( new QLabel( "时间:" ) );
    timeRangeCombo_ = new QComboBox();
    timeRangeCombo_->addItems( { "10m", "30m", "1h", "6h", "12h", "24h", "2d", "自定义..." } );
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
             this, &VLogsQueryWidget::onQueryReturnPressed );
    connect( excludeEdit_, &QLineEdit::returnPressed,
             this, &VLogsQueryWidget::onQueryReturnPressed );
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
    // 最后一项是"自定义..."
    customTimeWidget_->setVisible( index == timeRangeCombo_->count() - 1 );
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
