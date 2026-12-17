#pragma once

#include "SessionStore.h"
#include <QWizard>

class QRadioButton;
class QListWidget;
class QPushButton;
class QThread;
class RoomSession;
class RoomPreviewPage;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QToolButton;

class ConnectionWizard : public QWizard {
    Q_OBJECT
public:
    explicit ConnectionWizard(const UserProfile& profile, QWidget* parent = nullptr,
                              const RoomSpec* existing = nullptr);
    ~ConnectionWizard() override;
    RoomSpec roomSpec() const { return result_; }
    QString displayName() const;
    void prepareLocalClient();

protected:
    bool validateCurrentPage() override;
    int nextId() const override;

private:
    void updateDetails();
    void invalidatePreview();
    void inspectRoom();
    void updateResources();
    oschat::BackendKind selectedBackend() const;
    QLineEdit* profile_;
    QComboBox* backend_;
    QLineEdit* roomName_;
    QLabel* roomLabel_;
    QLabel* description_;
    QRadioButton* join_;
    QRadioButton* create_;
    QLabel* actionDescription_;
    RoomPreviewPage* preview_;
    QLabel* previewStatus_;
    QLabel* previewSettings_;
    QListWidget* participants_;
    QLineEdit* previewMemory_;
    QLineEdit* previewSemaphore_;
    QPushButton* refresh_;
    QThread* inspectionThread_ = nullptr;
    RoomSession* inspector_ = nullptr;
    quint64 inspectionRequest_ = 0;
    QLineEdit* address_;
    QSpinBox* port_;
    QComboBox* bind_;
    QLabel* bindLabel_;
    QWidget* socketSettings_;
    QLabel* addressLabel_;
    QToolButton* advanced_;
    QWidget* resourceSettings_;
    QCheckBox* custom_;
    QLineEdit* memory_;
    QLineEdit* semaphore_;
    QLabel* error_;
    RoomSpec result_;
};
