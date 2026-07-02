#include "ParameterDialog.h"
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QGroupBox>
#include <QLabel>
#include <QMessageBox>

ParameterDialog::ParameterDialog(CConfigManager* cfg, QWidget* parent)
    : QDialog(parent), m_cfg(cfg)
{
    setWindowTitle("参数设置");
    setMinimumWidth(400);
    setupUI();
    loadFromConfig();
}

void ParameterDialog::setupUI()
{
    auto* mainLayout = new QVBoxLayout(this);

    // ── 串口设置 ───────────────────────────────
    auto* serialGroup = new QGroupBox("串口设置", this);
    auto* serialForm = new QFormLayout(serialGroup);

    m_portCombo = new QComboBox(this);
    m_portCombo->setEditable(true);
    m_portCombo->addItems({"/dev/ttyUSB0", "/dev/ttyUSB1", "/dev/ttyS0",
                           "COM1", "COM3", "COM5"});
    serialForm->addRow("端口:", m_portCombo);

    m_baudCombo = new QComboBox(this);
    m_baudCombo->addItems({"9600", "19200", "38400", "57600", "115200",
                           "230400", "460800", "921600"});
    m_baudCombo->setCurrentText("115200");
    serialForm->addRow("波特率:", m_baudCombo);

    m_dataBits = new QComboBox(this);
    m_dataBits->addItems({"8", "7", "6", "5"});
    m_dataBits->setCurrentText("8");
    serialForm->addRow("数据位:", m_dataBits);

    m_parity = new QComboBox(this);
    m_parity->addItems({"NONE", "ODD", "EVEN"});
    serialForm->addRow("校验位:", m_parity);

    m_stopBits = new QComboBox(this);
    m_stopBits->addItems({"1", "1.5", "2"});
    m_stopBits->setCurrentText("1");
    serialForm->addRow("停止位:", m_stopBits);

    m_rs485Check = new QCheckBox("RS485 模式（半双工，RTS自动方向控制）", this);
    m_rs485Check->setChecked(true);
    serialForm->addRow(m_rs485Check);

    m_simCheck = new QCheckBox("模拟模式（无需硬件，演示用）", this);
    serialForm->addRow(m_simCheck);

    mainLayout->addWidget(serialGroup);

    // ── 雷达设置 ───────────────────────────────
    auto* radarGroup = new QGroupBox("雷达设置", this);
    auto* radarForm = new QFormLayout(radarGroup);

    m_maxRange = new QSpinBox(this);
    m_maxRange->setRange(1000, 100000);
    m_maxRange->setSingleStep(1000);
    m_maxRange->setValue(15000);
    m_maxRange->setSuffix(" mm");
    radarForm->addRow("最大量程:", m_maxRange);

    m_angleStep = new QSpinBox(this);
    m_angleStep->setRange(1, 360);
    m_angleStep->setValue(36);
    m_angleStep->setSuffix(" °/s");
    radarForm->addRow("角度步进:", m_angleStep);

    m_autoStart = new QCheckBox("启动时自动开始采集", this);
    radarForm->addRow(m_autoStart);

    mainLayout->addWidget(radarGroup);
    mainLayout->addStretch();

    // ── 按钮 ───────────────────────────────────
    auto* btnLayout = new QHBoxLayout;
    auto* okBtn = new QPushButton("确定", this);
    auto* applyBtn = new QPushButton("应用", this);
    auto* cancelBtn = new QPushButton("取消", this);

    connect(okBtn, &QPushButton::clicked, this, &ParameterDialog::onOK);
    connect(applyBtn, &QPushButton::clicked, this, &ParameterDialog::onApply);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    btnLayout->addStretch();
    btnLayout->addWidget(okBtn);
    btnLayout->addWidget(applyBtn);
    btnLayout->addWidget(cancelBtn);
    mainLayout->addLayout(btnLayout);
}

void ParameterDialog::loadFromConfig()
{
    if (!m_cfg) return;

    m_portCombo->setCurrentText(
        QString::fromStdString(m_cfg->get<std::string>("Serial", "Port", "/dev/ttyUSB0")));
    m_baudCombo->setCurrentText(
        QString::number(m_cfg->get<int>("Serial", "BaudRate", 115200)));
    m_dataBits->setCurrentText(
        QString::number(m_cfg->get<int>("Serial", "DataBits", 8)));
    m_rs485Check->setChecked(m_cfg->get<int>("Serial", "RS485", 1) != 0);
    m_simCheck->setChecked(m_cfg->get<int>("Serial", "Simulation", 0) != 0);
    m_maxRange->setValue(m_cfg->get<int>("Radar", "MaxRange", 15000));
}

void ParameterDialog::saveToConfig()
{
    if (!m_cfg) return;

    m_cfg->set<std::string>("Serial", "Port", m_portCombo->currentText().toStdString());
    m_cfg->set<int>("Serial", "BaudRate", m_baudCombo->currentText().toInt());
    m_cfg->set<int>("Serial", "DataBits", m_dataBits->currentText().toInt());
    m_cfg->set<int>("Serial", "RS485", m_rs485Check->isChecked() ? 1 : 0);
    m_cfg->set<int>("Serial", "Simulation", m_simCheck->isChecked() ? 1 : 0);
    m_cfg->set<int>("Radar", "MaxRange", m_maxRange->value());
    m_cfg->save();
}

void ParameterDialog::onOK()
{
    saveToConfig();
    accept();
}

void ParameterDialog::onApply()
{
    saveToConfig();
}
