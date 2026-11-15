#pragma once
#include "HistoryTypes.h"
#include <utility>
namespace netmeter {
std::pair<QDate,QDate> billingCycle(QDate today, int anchorDay); // Inclusive dates.
struct UsageSummary {
    std::uint64_t rx = 0, tx = 0;
    qint64 measuredMs = 0;
    int recordedDays = 0;
    QDate largestDay;
    std::uint64_t largestBytes = 0;
    bool saturated = false;
};
UsageSummary summarize(const HistoryResult& result);
QString csvField(QString value);
QByteArray reportHtml(const HistoryResult& current, const HistoryResult& previous);
}
