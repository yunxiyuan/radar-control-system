#pragma once

#include <QWidget>
#include <QListWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <deque>
#include <mutex>

/**
 * @brief 告警面板
 *
 * 替代 VC6 MFC 中分散在状态栏和自定义控件中的告警显示逻辑。
 */
class AlarmPanel : public QWidget {
    Q_OBJECT

public:
    explicit AlarmPanel(QWidget* parent = nullptr);

    void addAlarm(int code, const QString& message);

private slots:
    void onClearAll();
    void onAcknowledge();

private:
    QListWidget* m_list    = nullptr;
    QPushButton* m_ackBtn  = nullptr;
    QPushButton* m_clearBtn = nullptr;

    std::deque<std::pair<int, QString>> m_alarms;
    std::mutex m_mutex;
    static constexpr int MAX_ITEMS = 500;
};
