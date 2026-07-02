#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include "CConfigManager.h"

/**
 * @brief 参数设置对话框（替代 VC6 MFC 的 CDialog 子类）
 *
 * MFC 迁移映射:
 *   CDialog::DoModal()    → QDialog::exec()
 *   CEdit                 → QLineEdit
 *   CComboBox             → QComboBox
 *   DDX_Text() 数据交换   → 手动 get/set
 */
class ParameterDialog : public QDialog {
    Q_OBJECT

public:
    explicit ParameterDialog(CConfigManager* cfg, QWidget* parent = nullptr);

private slots:
    void onOK();
    void onApply();

private:
    void setupUI();
    void loadFromConfig();
    void saveToConfig();

    CConfigManager* m_cfg;

    // 串口设置
    QComboBox* m_portCombo   = nullptr;
    QComboBox* m_baudCombo   = nullptr;
    QComboBox* m_dataBits    = nullptr;
    QComboBox* m_parity      = nullptr;
    QComboBox* m_stopBits    = nullptr;
    QCheckBox* m_rs485Check  = nullptr;

    // 雷达设置
    QSpinBox*  m_maxRange    = nullptr;
    QSpinBox*  m_angleStep   = nullptr;
    QCheckBox* m_autoStart   = nullptr;
    QCheckBox* m_simCheck    = nullptr;  // 模拟模式
};
