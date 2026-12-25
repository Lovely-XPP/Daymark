#include "language.h"
#include "mcp_tools.h"
#include "reports.h"
#include "store.h"

#include <QDate>
#include <QSet>
#include <algorithm>
#include <climits>

namespace Mcp {
namespace {
using Object = QJsonObject;
using Array = QJsonArray;
struct Tool {
    QString name, description;
    Object fields;
    Array required;
    bool write = false;
};

Object integer(int low = 1, int high = INT_MAX)
{
    return {{"type","integer"},{"minimum",low},{"maximum",high}};
}

Object choice(Array options)
{
    return {{"type","string"},{"enum",options}};
}

Object stringField(int size, int min = 0)
{
    return {{"type","string"},{"maxLength",size},{"minLength",min}};
}

const auto flags = QStringList{"onlyCompleted","showProgress","showDates","showNotes",
                               "showProject","showSummary","showPlan","showOverdue"};

const QList<Tool> &catalog()
{
    const auto build = [] {
        const Object date{{"type","string"},{"format","date"},{"description",Language::tr("本地日期 YYYY-MM-DD")}};
        const Object status = choice({"todo","doing","waiting","done"});
        const Object priority = choice({"high","medium","low"});
        const Object boolean{{"type","boolean"}};
        const Object page{{"offset",integer(0)},{"limit",integer(1,100)}};
        Object tasks = page, logs = page;
        tasks.insert("status",status);
        tasks.insert("priority",priority);
        tasks.insert("projectId",integer(0));
        tasks.insert("today",boolean);
        tasks.insert("query",stringField(200,1));
        logs.insert("taskId",integer());
        logs.insert("from",date);
        logs.insert("to",date);
        Object report{{"period",choice({"daily","weekly"})},{"date",date},
                      {"style",choice({"classic","progress","project","date"})}};
        for (const auto &key : flags) report.insert(key,boolean);
        Object schedule = date;
        schedule.remove("format");
        schedule.insert("description",Language::tr("YYYY-MM-DD，空字符串清除日期"));
        Object create{{"title",stringField(500,1)},{"description",stringField(10000)},
                      {"priority",priority},{"projectId",integer(0)},{"startDate",schedule},{"dueDate",schedule}};
        Object edit = create;
        edit.insert("taskId",integer());
        create.insert("predecessorId",integer());
        return QList<Tool>{
            {"list_projects",Language::tr("列出个人工作台可见的项目。列表从 offset 开始，默认 50 条。"),page,{}},
            {"list_tasks",Language::tr("按优先级、截止日期列出我的任务。today=true 仅进行中和等待反馈。query 搜索标题和描述，projectId=0 表示无项目。"),tasks,{}},
            {"get_task",Language::tr("查询我的单个任务，包括描述、最新进度说明和接续关系。"),{{"taskId",integer()}},{"taskId"}},
            {"list_progress_logs",Language::tr("按新到旧查询本人进度日志。可按任务和起止日期筛选，含首尾两天。"),logs,{}},
            {"generate_report",Language::tr("生成本人日报或周报。默认今天，沿用日序模板和显示选项，可临时覆盖。不会修改草稿。"),report,{"period"}},
            {"create_project",Language::tr("新建项目。颜色使用 #RRGGBB。"),
             {{"name",stringField(200,1)},{"description",stringField(10000)},{"color",stringField(7,7)},{"dueDate",date}},{"name"},true},
            {"create_task",Language::tr("为本人新建待开始任务，可指定已完成的前序任务 predecessorId。进度请另用 log_progress。"),create,{"title"},true},
            {"update_task",Language::tr("修改本人任务，传入 taskId 和要变更的字段。projectId=0 表示移出项目。"),edit,{"taskId"},true},
            {"log_progress",Language::tr("追加进度日志，progress 是绝对百分比。默认今天，可补录过去的 logDate。todo=0，done=100，doing/waiting<100。返回回放后的当前任务。"),
             {{"taskId",integer()},{"progress",integer(0,100)},{"status",status},{"progressNote",stringField(10000,1)},{"logDate",date}},
             {"taskId","progress","progressNote"},true}
        };
    };
    if (Language::english()) {
        static const auto english = build();
        return english;
    }
    static const auto chinese = build();
    return chinese;
}

const Tool *findTool(const QString &name)
{
    for (const auto &tool : catalog())
        if (tool.name == name) return &tool;
    return nullptr;
}

QString validate(const Tool &tool, const Object &args)
{
    for (const auto &key : tool.required)
        if (!args.contains(key.toString())) return Language::tr("缺少参数 ") + key.toString();
    for (auto i = args.begin(); i != args.end(); ++i) {
        const auto field = tool.fields.value(i.key()).toObject();
        const auto v = i.value();
        const auto type = field.value("type").toString();
        bool ok = false;
        if (type == "integer") {
            ok = v.isDouble() && v.toInt(-1) >= field.value("minimum").toInt()
                 && v.toInt() <= field.value("maximum").toInt();
        } else if (type == "boolean") {
            ok = v.isBool();
        } else if (type == "string" && v.isString()) {
            const auto s = v.toString();
            ok = !s.contains(QChar::Null) && s.size() <= field.value("maxLength").toInt(10000)
                 && s.trimmed().size() >= field.value("minLength").toInt()
                 && (!field.contains("enum") || field.value("enum").toArray().contains(v));
            if (field.value("format") == "date" || (!s.isEmpty() && i.key().endsWith("Date")))
                ok &= !s.isEmpty() && QDate::fromString(s,Qt::ISODate).toString(Qt::ISODate) == s;
        }
        if (!ok) return Language::tr("不支持的参数或参数值无效 ") + i.key();
    }
    return {};
}

QVariantMap byId(const QVariantList &rows, int id)
{
    for (const auto &row : rows)
        if (row.toMap().value("id").toInt() == id) return row.toMap();
    return {};
}

Object publicRow(QVariantMap row)
{
    for (const auto key : {"isDemo","assigneeId","assigneeName"}) row.remove(key);
    return Object::fromVariantMap(row);
}

Object page(const QVariantList &rows, const Object &args)
{
    const auto start = args.value("offset").toInt();
    const auto end = std::min<qsizetype>(rows.size(), qsizetype(start) + args.value("limit").toInt(50));
    Array items;
    for (qsizetype i = start; i < end; ++i) items.append(publicRow(rows.at(i).toMap()));
    return {{"items",items},{"total",rows.size()},{"offset",start},{"hasMore",end < rows.size()}};
}

bool earlier(const QVariant &a, const QVariant &b)
{
    const auto x = a.toMap(), y = b.toMap();
    static const QStringList order{"high","medium","low"};
    const int p = order.indexOf(x.value("priority").toString()), q = order.indexOf(y.value("priority").toString());
    if (p != q) return p < q;
    const auto d = x.value("dueDate").toString(), e = y.value("dueDate").toString();
    if (d != e) return !d.isEmpty() && (e.isEmpty() || d < e);
    return x.value("id").toInt() > y.value("id").toInt();
}
} // namespace

Array tools(bool allowWrite)
{
    Array result;
    for (const auto &t : catalog()) {
        if (t.write && !allowWrite) continue;
        const Object schema{{"type","object"},{"properties",t.fields},{"required",t.required},{"additionalProperties",false}};
        result.append(Object{{"name",t.name},{"description",t.description},{"inputSchema",schema},
                             {"annotations",Object{{"readOnlyHint",!t.write},{"openWorldHint",false},
                                                   {"destructiveHint",t.name == "update_task" || t.name == "log_progress"}}}});
    }
    return result;
}

bool known(const QString &name, bool allowWrite)
{
    const auto *t = findTool(name);
    return t && (!t->write || allowWrite);
}

bool writable(const QString &name)
{
    const auto *t = findTool(name);
    return t && t->write;
}

Object failure(const QString &message) { return {{"error",message}}; }

Object execute(Store &db, bool allowWrite, const QString &name, const Object &args)
{
    if (!known(name,allowWrite)) return failure(Language::tr("工具不可用，请检查日序的 MCP 写入权限。"));
    if (db.needsSetup()) return failure(Language::tr("请先在日序中完成个人设置。"));
    const auto error = validate(*findTool(name),args);
    if (!error.isEmpty()) return failure(error);
    auto fields = args.toVariantMap();
    if (name == "generate_report") {
        const bool weekly = fields.take("period") == "weekly";
        const auto date = args.value("date").toString(QDate::currentDate().toString(Qt::ISODate));
        fields.remove("date");
        QVariantMap options{{"style","classic"}};
        for (const auto &flag : flags) options.insert(flag,flag == "showNotes");
        options.insert(db.reportOptions(weekly));
        options.insert(fields);
        const auto text = Reports().generateWithOptions(db.tasks(),db.projects(),db.members(),db.events(),
                                                         date,weekly,1,options);
        return {{"date",date},{"period",args.value("period")},{"text",text}};
    }
    if (name == "create_project") {
        const int id = db.saveProject(fields);
        return id ? publicRow(byId(db.projects(),id)) : failure(db.lastError());
    }

    // Match Desk.personal. Empty projects remain visible, other people's
    // exclusive projects cannot be discovered or used as write targets.
    QVariantList tasks;
    QSet<int> mine, others;
    const auto all = db.tasks();
    for (const auto &item : all) {
        const auto task = item.toMap();
        const bool own = task.value("assigneeId").toInt() == 1;
        (own ? mine : others).insert(task.value("projectId").toInt());
        if (own) tasks.append(item);
    }
    others.subtract(mine);
    const auto &hidden = others;
    if (name == "list_projects") {
        auto projects = db.projects();
        projects.removeIf([&](const QVariant &item){ return hidden.contains(item.toMap().value("id").toInt()); });
        return page(projects,args);
    }
    const int project = args.value("projectId").toInt();
    if (project && (hidden.contains(project) || byId(db.projects(),project).isEmpty()))
        return failure(Language::tr("找不到可用的项目。"));
    if (name == "list_tasks") {
        const auto query = args.value("query").toString().trimmed();
        tasks.removeIf([&](const QVariant &item) {
            const auto t = item.toMap();
            const auto status = t.value("status").toString();
            if (args.value("today").toBool() && status != "doing" && status != "waiting") return true;
            for (const auto key : {"projectId","status","priority"})
                if (args.contains(key) && fields.value(key) != t.value(key)) return true;
            return !query.isEmpty() && !t.value("title").toString().contains(query,Qt::CaseInsensitive)
                   && !t.value("description").toString().contains(query,Qt::CaseInsensitive);
        });
        std::sort(tasks.begin(),tasks.end(),earlier);
        return page(tasks,args);
    }
    const int id = fields.take("taskId").toInt();
    const auto task = byId(tasks,id);
    if (id && task.isEmpty()) return failure(Language::tr("找不到本人的任务。"));
    if (name == "get_task") return publicRow(task);
    if (name == "list_progress_logs") {
        const auto from = args.value("from").toString(), to = args.value("to").toString("9999-12-31");
        if (from > to) return failure(Language::tr("开始日期晚于结束日期。"));
        auto logs = db.progressHistory(id,1);
        logs.removeIf([&](const QVariant &item){
            const auto day = item.toMap().value("at").toString().left(10);
            return day < from || day > to;
        });
        return page(logs,args);
    }
    if (name == "log_progress") {
        const auto status = args.value("status").toString();
        const int progress = args.value("progress").toInt();
        if (!status.isEmpty() && ((status == "todo" && progress != 0) || ((status == "done") != (progress == 100))))
            return failure(Language::tr("状态与进度不匹配。"));
    } else if (name == "update_task") {
        if (fields.isEmpty()) return failure(Language::tr("请指定需要修改的字段。"));
    } else if (name != "create_task") {
        return failure(Language::tr("未知工具。"));
    }
    fields.insert("id",id);
    fields.insert("assigneeId",1);
    const int saved = db.saveTask(fields);
    return saved ? publicRow(byId(db.tasks(),saved)) : failure(db.lastError());
}
} // namespace Mcp
