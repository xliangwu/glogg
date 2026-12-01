# VictoriaLogs 远程查询功能设计

## 概述

为 glogg 增加远程日志查询能力，通过 VictoriaLogs API 查询 stdout/syslog 日志，查询结果以"虚拟文件"方式复用现有 CrawlerWidget 展示。

## 设计决策

| 决策项 | 选择 | 理由 |
|--------|------|------|
| 结果展示方式 | 混合方式：查询条件在新工具栏，结果以 Tab 形式打开在 CrawlerWidget 中 | 复用现有日志浏览、过滤、搜索功能 |
| 数据桥接方式 | 临时文件：API 响应写入临时文件，复用 LogData::attachFile() | 对现有代码改动最小，风险低 |
| 时间范围 | 预设快捷选项 + 自定义日期时间选择器 | 兼顾快速操作和精确选择 |
| 查询栏位置 | 顶部工具栏区域下方，始终可见 | 简洁直观 |
| 凭据存储 | QSettings 明文存储 | 内部工具场景，简单直接 |
| 服务管理入口 | Tools 菜单独立项 "服务管理..." | 与查询栏解耦，职责清晰 |
| 查询构造 | 所有索引参数存在服务配置中，用户只输入关键词 | 降低用户操作复杂度 |
| Tab 行为 | 每次查询新建 Tab | 支持多结果对比 |
| limit 参数 | 全局配置，默认 5000 | 统一管理 |

## 架构

### 新增文件

```
src/vectorlog/
├── vlogsclient.h/cpp          # VictoriaLogs API HTTP 客户端
├── vlogsconfig.h/cpp          # 持久化配置（账号密码、limit、服务列表）
├── vlogsquerywidget.h/cpp     # 顶部查询栏 UI 组件
├── vlogsquerydialog.h/cpp/ui  # 服务管理对话框
└── vlogsquerytask.h/cpp       # 查询任务协调器
```

### 数据流

```
用户输入(关键词 + 时间范围 + 服务选择)
  → VLogsQueryWidget（UI 收集参数）
  → VLogsQueryTask::execute()（协调查询流程）
  → VLogsClient::queryLogs()（异步 HTTP POST）
  → 收到 API 响应文本
  → 写入临时文件 QDir::tempPath()/glogg_vlogs_<timestamp>.log
  → 发出 fileReady(path, title) 信号
  → MainWindow::openVirtualFile()
  → Session::open() → LogData::attachFile() → CrawlerWidget Tab 展示
```

### 组件职责

- **VLogsClient**：封装 QNetworkAccessManager，构造 HTTP Basic Auth 请求，根据日志类型选择 API 端点（`/stdout/select/logsql/query` 或 `/syslog/select/logsql/query`），发送 POST 表单数据，返回原始响应文本
- **VLogsConfig**：实现 Persistable 接口，存储/加载所有远程查询配置到 QSettings
- **VLogsQueryWidget**：查询栏 UI，包含服务下拉框、关键词输入、时间范围选择、查询/停止按钮
- **VLogsQueryDialog**：服务管理对话框，支持增删改服务及其索引参数
- **VLogsQueryTask**：协调器，管理单次查询的完整生命周期（发请求→写文件→通知主窗口）

## 数据模型

### VLogsService

```cpp
struct VLogsService {
    QString name;           // 服务显示名称
    QString logType;        // "stdout" 或 "syslog"

    // Syslog 参数
    QString appName;        // app_name 索引字段
    QString k8sCluster;     // k8scluster 索引字段（可选）

    // Stdout 参数
    QString podProject;     // pod_project 索引字段
    QString fields;         // 可选的 fields 过滤，如 "_time, pod_name, _msg"
};
```

注：`k8sCluster` 为通用字段，stdout 和 syslog 均可使用。

### VLogsConfig

```cpp
class VLogsConfig : public Persistable {
    QString username_;              // API 用户名
    QString password_;              // API 密码
    QString baseUrl_;               // 默认 "https://vlogs-api.aispeech.com"
    int limit_;                     // 默认 5000
    QList<VLogsService> services_;  // 服务列表

    void saveToStorage(QSettings& settings) const;
    void retrieveFromStorage(QSettings& settings);
};
```

### QSettings 存储格式

```ini
[vlogs]
username=xxx
password=xxx
baseUrl=https://vlogs-api.aispeech.com
limit=5000

[vlogs/services]
size=2
1\name=DDSServer
1\logType=stdout
1\k8sCluster=d1-prod
1\podProject=ddsserver-fullduplex
1\fields=_time, pod_name, _msg
2\name=CNLUser
2\logType=syslog
2\appName=cnluserverlog
2\k8sCluster=d1-prod
```

## 查询语句构造

### Syslog

```
// 如果配置了 k8sCluster：
query = {app_name="<appName>", k8scluster="<k8sCluster>"} AND <keyword>
// 否则：
query = {app_name="<appName>"} AND <keyword>
start = <时间范围>
end   = <结束时间>
limit = <全局limit>
```

端点：`POST <baseUrl>/syslog/select/logsql/query`

### Stdout

```
query = {k8scluster="<k8sCluster>", pod_project="<podProject>"} AND "<keyword>"
// 如果配置了 fields：
query += " | fields " + fields
start = <时间范围>
end   = <结束时间>
limit = <全局limit>
```

端点：`POST <baseUrl>/stdout/select/logsql/query`

### HTTP 请求格式

- Method: POST
- Content-Type: application/x-www-form-urlencoded
- Authorization: Basic base64(username:password)
- Body: query=...&start=...&end=...&limit=...

## UI 设计

### 查询栏（始终可见，工具栏下方）

```
┌─────────────────────────────────────────────────────────────────────────┐
│ [服务: ▼ DDSServer] [关键词: ___________] [时间: ▼ 5m] [🔍查询] [⏹停止] │
└─────────────────────────────────────────────────────────────────────────┘
```

时间范围预设：`5m | 15m | 30m | 1h | 6h | 24h | 7d | 自定义...`

选择"自定义"时展开第二行：
```
│ [开始: yyyy-MM-dd HH:mm] [结束: yyyy-MM-dd HH:mm]                       │
```

自定义时间传给 API 时使用 RFC3339 格式：`start=2024-12-01T08:00:00Z&end=2024-12-01T12:00:00Z`

### 服务管理对话框（Tools → 服务管理...）

- 左侧：服务列表（QListWidget）+ 添加/删除按钮
- 右侧：选中服务的属性编辑区
  - 通用：名称、日志类型（QComboBox: stdout/syslog）、k8sCluster（可选，两种类型均可填写）
  - Stdout 参数组：pod_project、fields
  - Syslog 参数组：app_name
- 切换日志类型时自动显示/隐藏对应参数区域
- 底部：OK / Cancel / Apply 按钮

### OptionsDialog 新增 Tab

在现有的 Options 对话框中增加 "VictoriaLogs" Tab 页：
- 用户名（QLineEdit）
- 密码（QLineEdit, echoMode=Password）
- 服务器地址（QLineEdit, 默认 https://vlogs-api.aispeech.com）
- 返回条数上限（QSpinBox, 默认 5000）

## 集成与生命周期

### Tab 标题格式

`[VLogs] <服务名> <MM-dd HH:mm>`

示例：`[VLogs] DDSServer 12-02 14:30`

### 临时文件管理

- **路径生成**：`QDir::tempPath() + "/glogg_vlogs_" + timestamp + ".log"`
  - `QDir::tempPath()` 自动适配各平台（Linux: `/tmp`, macOS: `/tmp`, Windows: `C:\Users\xxx\AppData\Local\Temp`）
- **清理时机**：
  - Tab 关闭时：通过 `virtualFileMap_[view]` 查找并 `QFile::remove()`，然后从 map 中移除
  - 应用退出时：遍历 `virtualFileMap_` 删除所有临时文件

### Session 保存/恢复

远程查询 Tab **不参与** Session 持久化。`Session::save()` 时跳过 `virtualFileMap_` 中记录的视图。

### MainWindow 新增成员

```cpp
// 查询栏
VLogsQueryWidget* vlogsQueryWidget_;

// 临时文件映射：ViewInterface* → temp file path
// 使用 widget 指针而非 tab index，因为 index 在关闭 Tab 时会移位
QHash<const ViewInterface*, QString> virtualFileMap_;

// 新增方法
void openVirtualFile(const QString& tempFilePath, const QString& tabTitle);
```

## 错误处理

| 场景 | 处理方式 |
|------|----------|
| 网络超时/连接失败 | 查询栏下方显示红色错误提示："连接失败: <错误详情>" |
| HTTP 401/403 | 提示 "认证失败，请检查用户名密码" |
| API 返回空结果 | 打开 Tab，内容为提示信息 "查询无结果 (Query returned 0 lines)" |
| 查询进行中重复点击 | 查询按钮置灰禁用，停止按钮启用 |
| 服务列表为空 | 查询按钮禁用，显示提示 "请先配置服务" |
| 临时文件写入失败 | 错误提示 "无法创建临时文件" |

## 构建系统变更

### glogg.pro

```
QT += network   # 已存在，无需修改

SOURCES += \
    src/vectorlog/vlogsclient.cpp \
    src/vectorlog/vlogsconfig.cpp \
    src/vectorlog/vlogsquerywidget.cpp \
    src/vectorlog/vlogsquerydialog.cpp \
    src/vectorlog/vlogsquerytask.cpp

HEADERS += \
    src/vectorlog/vlogsclient.h \
    src/vectorlog/vlogsconfig.h \
    src/vectorlog/vlogsquerywidget.h \
    src/vectorlog/vlogsquerydialog.h \
    src/vectorlog/vlogsquerytask.h

FORMS += src/vectorlog/vlogsquerydialog.ui
```

### main.cpp 配置注册

```cpp
#include "vectorlog/vlogsconfig.h"

// 在 registerPersistable 序列中增加：
GetPersistentInfo().registerPersistable(
    std::make_shared<VLogsConfig>(), QString("vlogsConfig"));
```
