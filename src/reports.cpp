#include "language.h"
#include "reports.h"

#include <QClipboard>
#include <QDate>
#include <QGuiApplication>
#include <QHash>
#include <QMap>
#include <QLocale>
#include <QSaveFile>
#include <QStringList>

#include <algorithm>
#include <utility>

namespace {
using Row = QVariantMap;

QDate day(const QString &timestamp)
{
    return QDate::fromString(timestamp.left(10), Qt::ISODate);
}

// Each user-supplied line is literal Markdown text. In particular, a continuation
// line must not start its own heading, list, quote, image or HTML element.
QString escapedLine(const QString &text)
{
    QString result;
    bool leadingDigits = true;
    for (const auto ch : text) {
        if (QStringLiteral("\\`*_[]<>~|&").contains(ch)
            || (result.isEmpty() && QStringLiteral("#+-=").contains(ch))
            || (leadingDigits && !result.isEmpty() && (ch == '.' || ch == ')')))
            result += QLatin1Char('\\');
        result += ch;
        leadingDigits &= ch.isDigit();
    }
    return result;
}

QString plain(const QString &text)
{
    return escapedLine(text.simplified());
}

QString noteText(QString text)
{
    text.replace("\r\n", "\n").replace('\r', '\n');
    text.replace(QChar::LineSeparator, '\n').replace(QChar::ParagraphSeparator, '\n');
    QStringList lines;
    for (const auto &line : text.split('\n')) {
        const auto trimmed = line.trimmed();
        if (!trimmed.isEmpty())
            lines << escapedLine(trimmed);
    }
    // Hard line breaks stay inside the current nested list item in previews and exports.
    return lines.join(QStringLiteral("  \n    "));
}

QHash<int, QString> names(const QVariantList &rows)
{
    QHash<int, QString> result;
    for (const auto &item : rows) {
        const auto row = item.toMap();
        result.insert(row.value("id").toInt(), plain(row.value("name").toString()));
    }
    return result;
}

bool earlier(const Row &a, const Row &b)
{
    const auto lhs = a.value("at").toString(), rhs = b.value("at").toString();
    return lhs == rhs ? a.value("id").toInt() < b.value("id").toInt() : lhs < rhs;
}

enum class Style { Classic, Progress, Project, Date };

Style reportStyle(const QVariantMap &options)
{
    const auto style = options.value("style").toString();
    if (style == "progress") return Style::Progress;
    if (style == "project") return Style::Project;
    if (style == "date") return Style::Date;
    return Style::Classic;
}

struct Activity {
    Row first, last, completion;
    QList<Row> notes;
    bool reopened = false;

    void add(const Row &event, bool completed, bool keepNote)
    {
        if (first.isEmpty() || earlier(event, first))
            first = event;
        if (last.isEmpty() || earlier(last, event))
            last = event;
        if (completed && (completion.isEmpty() || earlier(completion, event)))
            completion = event;
        if (keepNote)
            notes.append(event);
        reopened |= event.value("kind") == "reopened";
    }
};

// The cutoff snapshot and the last completion follow the task across owners.
// Only events belonging to the requested member contribute to their activity.
struct History {
    Row snapshot, lastCompletion;
    Activity period;
    QMap<QDate, Activity> days;
};

enum Section { Completed, Overdue, Updates, Pending, Upcoming };
struct Entry {
    int group;
    QString heading;
    int progressRank;
    QDate date;
    int id;
    QString text;
};
} // namespace

QString Reports::generate(const QVariantList &tasks, const QVariantList &projects,
                          const QVariantList &members, const QVariantList &events,
                          const QString &date, bool weekly, int memberId) const
{
    return generateWithOptions(tasks, projects, members, events, date, weekly, memberId, {});
}

QString Reports::generateWithOptions(const QVariantList &tasks, const QVariantList &projects,
                                     const QVariantList &members, const QVariantList &events,
                                     const QString &date, bool weekly, int memberId,
                                     const QVariantMap &options) const
{
    const auto selected = QDate::fromString(date, Qt::ISODate);
    if (!selected.isValid())
        return Language::tr("请选择有效的报告日期。");

    const auto style = reportStyle(options);
    const bool onlyCompleted = options.value("onlyCompleted", false).toBool();
    const bool showProgress = options.value("showProgress", true).toBool();
    const bool showDates = options.value("showDates", true).toBool();
    const bool showNotes = options.value("showNotes", true).toBool();
    const bool showProject = options.value("showProject", true).toBool();
    const bool showSummary = options.value("showSummary", true).toBool();
    const bool showPlan = options.value("showPlan", true).toBool();
    const bool showOverdue = options.value("showOverdue", true).toBool();

    const auto start = weekly ? selected.addDays(1 - selected.dayOfWeek()) : selected;
    const auto end = weekly ? start.addDays(6) : start;
    const auto cutoff = std::min(end, QDate::currentDate());
    const auto nextEnd = end.addDays(weekly ? 7 : 1);
    const auto projectNames = names(projects), memberNames = names(members);
    auto belongs = [memberId](const Row &row) {
        return !memberId || memberId == row.value("assigneeId").toInt();
    };
    auto assigneeName = [&memberNames](const Row &row) {
        const int id = row.value("assigneeId").toInt();
        if (!id) return Language::tr("未分配");
        return row.contains("assigneeName") ? plain(row.value("assigneeName").toString())
                                          : memberNames.value(id, Language::tr("已移除成员"));
    };
    auto isDone = [](const Row &row) {
        return row.value("status") == "done" || row.value("progress").toInt() == 100;
    };

    QHash<int, History> histories;
    for (const auto &item : events) {
        const auto event = item.toMap();
        const auto when = day(event.value("at").toString());
        if (!when.isValid() || when > cutoff)
            continue;
        auto &history = histories[event.value("taskId").toInt()];
        if (history.snapshot.isEmpty() || earlier(history.snapshot, event))
            history.snapshot = event;
        if (when < start)
            continue;
        const auto kind = event.value("kind").toString();
        const bool completed = kind == "completed" || (kind == "created" && isDone(event));
        if (onlyCompleted && completed
            && (history.lastCompletion.isEmpty() || earlier(history.lastCompletion, event)))
            history.lastCompletion = event;
        if (!belongs(event))
            continue;
        const bool hasNote = !event.value("progressNote").toString().trimmed().isEmpty();
        if (!hasNote && (kind == "deleted" || kind == "updated"))
            continue;
        const bool splitDays = style == Style::Date && weekly;
        history.period.add(event, completed, showNotes && hasNote && !splitDays);
        if (splitDays)
            history.days[when].add(event, completed, showNotes && hasNote);
    }

    // Tasks without history can supply a plan, provided their current values
    // were already known on the selected date.
    for (const auto &item : tasks) {
        const auto task = item.toMap();
        if (day(task.value("updatedAt").toString()) > cutoff
            || day(task.value("createdAt").toString()) > cutoff)
            continue;
        auto &history = histories[task.value("id").toInt()];
        if (history.snapshot.isEmpty())
            history.snapshot = task;
    }

    const QStringList headings{
        weekly ? Language::tr("本周完成") : Language::tr("今日完成"),
        Language::tr("逾期待跟进"), Language::tr("进展与新增"), Language::tr("进行中与临期待办"),
        weekly ? Language::tr("下周计划") : Language::tr("明日计划")};
    QList<Entry> entries;
    int completed = 0, changes = 0, overdue = 0;
    for (auto it = histories.begin(); it != histories.end(); ++it) {
        auto &history = it.value();
        auto &period = history.period;
        const auto &state = history.snapshot;
        const bool changed = !period.last.isEmpty();
        const bool removed = state.value("kind") == "deleted";
        const bool owned = belongs(state);
        const bool done = isDone(changed ? period.last : state);
        // A note on a previously finished task is not a new completion. Another
        // owner may also have reopened or finished the task after this member.
        const bool finishedHere = done && !period.completion.isEmpty();
        if (onlyCompleted && (!finishedHere || !isDone(state) || !belongs(history.lastCompletion)))
            continue;

        const auto due = day(state.value("dueDate").toString());
        const bool relevantDue = owned && !removed && !isDone(state) && due.isValid() && due <= nextEnd
                              && (start <= cutoff || due >= start);
        const bool hideReminder = relevantDue && ((!showOverdue && due < cutoff)
                                                || (!showPlan && due > end));
        const bool doing = (state.value("status") == "doing" || state.value("status") == "waiting") && start <= cutoff;
        if (!changed && (removed || !owned || done || hideReminder || (!relevantDue && !doing)))
            continue;

        // Count tasks once even if they appear under several dates.
        Section section = changed ? Updates : Pending;
        if (finishedHere) {
            section = Completed;
            ++completed;
        } else {
            changes += changed;
            if (relevantDue && !hideReminder) {
                if (due < cutoff) {
                    section = Overdue;
                    ++overdue;
                } else if (due > end) {
                    section = Upcoming;
                }
            }
        }

        auto append = [&](Activity &activity, bool latest) {
            const bool byDate = style == Style::Date && changed;
            const auto &row = !changed ? state : finishedHere && !byDate ? period.completion
                                                                          : activity.last;
            const auto activityDate = day(row.value("at").toString());
            const int progress = row.value("progress").toInt();
            const int previous = activity.first.value("previousProgress").toInt();
            const bool finished = isDone(row);
            const bool pending = !finished && row.value("status") == "todo";
            const bool waiting = !finished && row.value("status") == "waiting";
            const int project = row.value("projectId").toInt();
            const auto projectName = row.contains("projectName") ? plain(row.value("projectName").toString())
                                      : projectNames.value(project, Language::tr("已删除项目"));

            int group = section;
            QString heading = headings.at(section);
            if (style == Style::Progress) {
                group = finished ? 0 : pending ? 3 : waiting ? 2 : 1;
                heading = finished ? Language::tr("已完成") : waiting ? Language::tr("等待反馈")
                        : pending ? Language::tr("待开始")
                                                                        : Language::tr("进行中");
            } else if (style == Style::Project) {
                group = project;
                heading = project ? Language::tr("项目 · ") + projectName : Language::tr("未归属项目");
            } else if (byDate) {
                group = activityDate.dayOfWeek();
                heading = showDates ? activityDate.toString(Qt::ISODate) + QLatin1Char(' ') : QString();
                heading += QLocale(Language::english() ? "en_US" : "zh_CN").dayName(group, QLocale::ShortFormat);
            } else if (style == Style::Date) {
                // A due date is not evidence that the user worked on that day.
                group = 8 + section;
            }

            QStringList parts{plain(row.value("title").toString())};
            if (project && showProject && style != Style::Project)
                parts << projectName;
            if (!memberId) {
                parts << assigneeName(row);
                if (latest && !finished && !removed && row.value("assigneeId") != state.value("assigneeId"))
                    parts << Language::tr("当前负责人 ") + assigneeName(state);
            }
            if (showDates && changed && weekly && !byDate)
                parts.prepend(activityDate.toString("MM-dd"));
            if (activity.reopened && !finished)
                parts << Language::tr("重新打开");
            if (activity.first.value("kind") == "created" && !finished)
                parts << Language::tr("新增");
            if (waiting && style != Style::Progress)
                parts << Language::tr("等待反馈");
            if (showProgress && changed && previous != progress)
                parts << QStringLiteral("%1% → %2%").arg(previous).arg(progress);
            else if (waiting && showProgress)
                parts << QStringLiteral("%1%").arg(progress);
            else if (!finished && showProgress)
                parts << (pending ? Language::tr("待开始") : Language::tr("进行中 %1%").arg(progress));
            else if (!finished && !waiting && style != Style::Progress)
                parts << (pending ? Language::tr("待开始") : Language::tr("进行中"));
            if (finished && ((style == Style::Classic && !finishedHere)
                             || style == Style::Project || byDate))
                parts << Language::tr("已完成");
            if (latest && removed && owned)
                parts << Language::tr("已删除");

            // Plans and reminders describe the task at the cutoff, never an earlier day.
            if (latest && !finishedHere && relevantDue && !hideReminder) {
                if (showDates)
                    parts << Language::tr("%1 到期").arg(due.toString(Qt::ISODate));
                if (section == Overdue) {
                    if (showDates)
                        parts << Language::tr("逾期 %n 天", nullptr, int(due.daysTo(cutoff)));
                    else if (style != Style::Classic && heading != headings.at(Overdue))
                        parts << Language::tr("已逾期");
                } else if (section == Upcoming && heading != headings.at(Upcoming)) {
                    parts << headings.at(Upcoming);
                }
            }

            QString text = QStringLiteral("- ") + parts.join(QStringLiteral(" · "));
            std::sort(activity.notes.begin(), activity.notes.end(), earlier);
            for (const auto &note : std::as_const(activity.notes)) {
                QStringList detail;
                if (showDates) {
                    const auto at = note.value("at").toString();
                    const bool prefixDate = weekly && !byDate
                                         && (activity.notes.size() > 1 || day(at) != activityDate);
                    QString moment = prefixDate ? at.mid(5, 5) : QString();
                    if (activity.notes.size() > 1 && at.size() >= 16)
                        moment += (moment.isEmpty() ? QString() : QStringLiteral(" ")) + at.mid(11, 5);
                    if (!moment.isEmpty())
                        detail << moment;
                }
                if (!memberId && note.value("assigneeId") != row.value("assigneeId"))
                    detail << assigneeName(note);
                detail << noteText(note.value("progressNote").toString());
                text += QStringLiteral("\n  - ") + detail.join(QStringLiteral(" · "));
            }
            const auto sortDate = byDate || section == Completed || section == Updates ? activityDate : due;
            entries.append({group, heading, style == Style::Progress ? progress : 0, sortDate, it.key(), text});
        };

        if (history.days.isEmpty()) {
            append(period, true);
        } else if (onlyCompleted) {
            append(history.days[day(period.completion.value("at").toString())], true);
        } else {
            for (auto daily = history.days.begin(); daily != history.days.end(); ++daily)
                append(daily.value(), daily.key() == history.days.lastKey());
        }
    }
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        if (a.group != b.group)
            return a.group < b.group;
        if (a.progressRank != b.progressRank)
            return a.progressRank > b.progressRank;
        if (a.date.isValid() != b.date.isValid())
            return a.date.isValid();
        return a.date == b.date ? a.id < b.id : a.date < b.date;
    });

    QString title = weekly ? Language::tr("# 工作周报") : Language::tr("# 工作日报");
    if (showDates)
        title += weekly ? Language::tr(" · %1 至 %2").arg(start.toString(Qt::ISODate), end.toString(Qt::ISODate))
                        : QStringLiteral(" · ") + date;
    QStringList lines{title};
    if (showSummary) {
        QStringList summary{memberId ? memberNames.value(memberId, Language::tr("已移除成员"))
                                     : Language::tr("全部成员")};
        if (showDates)
            summary << Language::tr("截至 ") + cutoff.toString(Qt::ISODate);
        summary << Language::tr("完成 %1 项").arg(completed);
        if (!onlyCompleted)
            summary << Language::tr("进展及新增 %1 项").arg(changes);
        if (!onlyCompleted && showOverdue)
            summary << Language::tr("逾期 %1 项").arg(overdue);
        lines << QString() << summary.join(QStringLiteral(" · "));
    }
    int previousGroup = -1;
    for (const auto &entry : std::as_const(entries)) {
        if (entry.group != previousGroup) {
            lines << QString() << QStringLiteral("## ") + entry.heading << QString();
            previousGroup = entry.group;
        }
        lines << entry.text;
    }
    if (entries.isEmpty())
        lines << QString() << (onlyCompleted ? Language::tr("本期没有符合条件的已完成任务。")
                                            : Language::tr("本期暂无工作进展或待跟进事项。"));
    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

bool Reports::save(const QUrl &file, const QString &text) const
{
    if (!file.isLocalFile() || file.toLocalFile().isEmpty())
        return false;
    QSaveFile output(file.toLocalFile());
    if (!output.open(QIODevice::WriteOnly))
        return false;
    const auto bytes = text.toUtf8();
    return output.write(bytes) == bytes.size() && output.commit();
}

void Reports::copy(const QString &text) const
{
    if (auto *clipboard = QGuiApplication::clipboard())
        clipboard->setText(text);
}
