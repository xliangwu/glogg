#ifndef VLOGSQUERYDIALOG_H
#define VLOGSQUERYDIALOG_H

#include <QDialog>
#include <QAbstractButton>
#include <QListWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QSplitter>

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
