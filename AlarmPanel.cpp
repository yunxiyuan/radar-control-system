#include "AlarmPanel.h"
#include <QLabel>
#include <QHBoxLayout>
#include <QDateTime>

AlarmPanel::AlarmPanel(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);

    auto* title = new QLabel("<b>告警面板</b>", this);
    layout->addWidget(title);

    m_list = new QListWidget(this);
    m_list->setAlternatingRowColors(true);
    layout->addWidget(m_list);

    auto* btnLayout = new QHBoxLayout;
    m_ackBtn = new QPushButton("确认选中", this);
    m_clearBtn = new QPushButton("清除全部", this);

    connect(m_ackBtn, &QPushButton::clicked, this, &AlarmPanel::onAcknowledge);
    connect(m_clearBtn, &QPushButton::clicked, this, &AlarmPanel::onClearAll);

    btnLayout->addWidget(m_ackBtn);
    btnLayout->addWidget(m_clearBtn);
    layout->addLayout(btnLayout);

    setMinimumWidth(250);
}

void AlarmPanel::addAlarm(int code, const QString& message)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_alarms.push_back({code, message});
    if (m_alarms.size() > MAX_ITEMS) {
        m_alarms.pop_front();
    }

    QString timeStr = QDateTime::currentDateTime().toString("HH:mm:ss");
    QString itemText = QString("[%1] 告警%2: %3").arg(timeStr).arg(code).arg(message);

    // 颜色标识
    auto* item = new QListWidgetItem(itemText);
    if (code >= 200) {
        item->setForeground(Qt::red);      // 严重告警
    } else if (code >= 100) {
        item->setForeground(QColor(255, 165, 0)); // 警告
    } else {
        item->setForeground(Qt::yellow);   // 信息
    }

    m_list->insertItem(0, item);

    // 限制列表项数
    while (m_list->count() > 200) {
        delete m_list->takeItem(m_list->count() - 1);
    }
}

void AlarmPanel::onClearAll()
{
    m_list->clear();
    std::lock_guard<std::mutex> lock(m_mutex);
    m_alarms.clear();
}

void AlarmPanel::onAcknowledge()
{
    auto* item = m_list->currentItem();
    if (item) {
        item->setForeground(Qt::gray);
    }
}
