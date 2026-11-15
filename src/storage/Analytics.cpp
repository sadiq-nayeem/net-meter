#include "Analytics.h"
#include "core/AppAccounting.h"
#include <algorithm>
#include <limits>
namespace netmeter {
std::pair<QDate,QDate> billingCycle(QDate today, int day) {
    if (!today.isValid()) return {};
    day = std::clamp(day,1,31);
    const auto anchor = [day](QDate date) { return QDate(date.year(),date.month(),std::min(day,date.daysInMonth())); };
    auto begin = anchor(today);
    if (today < begin) begin = anchor(QDate(today.year(),today.month(),1).addMonths(-1));
    const auto next = anchor(QDate(begin.year(),begin.month(),1).addMonths(1));
    return {begin,next.addDays(-1)};
}
UsageSummary summarize(const HistoryResult& result) {
    UsageSummary sum;
    for (const auto& row : result.rows) {
        sum.rx = addCounter(sum.rx,row.downloaded,sum.saturated); sum.tx = addCounter(sum.tx,row.uploaded,sum.saturated);
        bool saturated = row.saturated;
        const auto bytes = addCounter(row.downloaded,row.uploaded,saturated); sum.saturated |= saturated;
        if (!sum.largestDay.isValid() || bytes > sum.largestBytes) { sum.largestDay=row.period; sum.largestBytes=bytes; }
        if (row.measuredMs > std::numeric_limits<qint64>::max()-sum.measuredMs) sum.saturated=true;
        else sum.measuredMs += row.measuredMs;
        ++sum.recordedDays;
    }
    return sum;
}
int quotaCrossing(std::uint64_t used, std::uint64_t limit, int warning, unsigned& delivered, int critical) {
    if (!limit) return 0;
    critical = std::clamp(critical,2,100); warning = std::clamp(warning,1,critical-1);
    const auto threshold = limit/100*unsigned(warning) + ((limit%100)*unsigned(warning)+99)/100;
    const auto high = limit/100*unsigned(critical) + ((limit%100)*unsigned(critical)+99)/100;
    if (used >= high && !(delivered&2)) { delivered|=3; return critical; }
    if (used >= threshold && !(delivered&1)) { delivered|=1; return warning; }
    return 0;
}
QString csvField(QString value) {
    const auto trim = value.trimmed();
    if (!trim.isEmpty() && QStringLiteral("=+-@").contains(trim.front())) value.prepend('\'');
    value.replace('"',"\"\""); return '"' + value + '"';
}
QByteArray reportHtml(const HistoryResult& current, const HistoryResult& previous) {
    if (!current.error.isEmpty() || !previous.error.isEmpty()) return {};
    const auto sum = summarize(current), before = summarize(previous);
    QString html = "<!doctype html><html lang=\"en\"><meta charset=\"utf-8\"><title>NetMeter usage report</title><style>body{font:16px system-ui;max-width:1000px;margin:40px auto;padding:20px;color:#182b3c}table{width:100%;border-collapse:collapse}td,th{padding:9px;text-align:right;border-bottom:1px solid #ccd5df}th:first-child,td:first-child{text-align:left}svg{width:100%;height:180px;background:#edf3f8}small{color:#526479}</style><h1>Network usage report</h1>";
    html += QString("<p>%1 to %2 · %3 · %4</p>").arg(current.query.from.toString(Qt::ISODate),current.query.through.toString(Qt::ISODate),QString::fromUtf8(current.query.zone.id()).toHtmlEscaped(),current.query.interfaceId.isEmpty()?"Selected interfaces over time":current.query.interfaceId.toHtmlEscaped());
    html += QString("<p>Download: <b>%1 bytes</b> · Upload: <b>%2 bytes</b> · %3 recorded days · %4 measured seconds</p>").arg(sum.rx).arg(sum.tx).arg(sum.recordedDays).arg(sum.measuredMs/1000.0,0,'f',3);
    html += QString("<p>Previous range %1 to %2: %3</p>").arg(previous.query.from.toString(Qt::ISODate),previous.query.through.toString(Qt::ISODate),before.recordedDays?QString("%1 download / %2 upload bytes").arg(before.rx).arg(before.tx):"No saved samples");
    if (sum.saturated || before.saturated) html += "<p>Some totals reached the accounting limit.</p>";
    html += "<p><small>Recorded interface usage; missing periods are not zero. LAN/VPN traffic and ISP billing may differ. History recording, retention and clock changes affect coverage.</small></p>";
    if (current.pruned || current.collectionLoss) html += "<p>Some records were pruned or could not be collected.</p>";
    double maximum = 1; for (const auto& row : current.rows) maximum=std::max(maximum,double(row.downloaded)+double(row.uploaded));
    const auto days = current.query.from.daysTo(current.query.through)+1;
    html += "<svg viewBox=\"0 0 1000 180\" role=\"img\" aria-label=\"Daily download and upload; gaps have no bars\">";
    for (const auto& row : current.rows) {
        const auto x = current.query.from.daysTo(row.period)*1000.0/days;
        const auto width=std::max(0.1,1000.0/days-1), rx=double(row.downloaded)*170/maximum, tx=double(row.uploaded)*170/maximum;
        html += QString("<rect x=\"%1\" y=\"%2\" width=\"%3\" height=\"%4\" fill=\"#227cae\"/><rect x=\"%1\" y=\"%5\" width=\"%3\" height=\"%6\" fill=\"#2f956c\"/>").arg(x).arg(180-rx).arg(width).arg(rx).arg(180-rx-tx).arg(tx);
    }
    html += "</svg><p>Blue: download · Green: upload</p><table><tr><th>Date</th><th>Download bytes</th><th>Upload bytes</th><th>Measured seconds</th></tr>";
    for (auto day=current.query.from; day<=current.query.through; day=day.addDays(1)) {
        const auto it=std::find_if(current.rows.begin(),current.rows.end(),[day](const auto& row){return row.period==day;});
        html += "<tr><td>"+day.toString(Qt::ISODate)+"</td>";
        if(it==current.rows.end()) html += "<td colspan=\"3\">No saved samples</td>";
        else html += QString("<td>%1</td><td>%2</td><td>%3</td>").arg(it->downloaded).arg(it->uploaded).arg(it->measuredMs/1000.0,0,'f',3);
        html += "</tr>";
    }
    return (html+"</table></html>").toUtf8();
}
}
