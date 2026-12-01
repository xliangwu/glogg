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
