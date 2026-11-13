# Document Search and Information Retrieval System in C

COMP1028 Programming and Algorithms · Autumn 2026 Group Coursework

## 项目简介

本项目计划用标准 C 和标准库实现一个面向英文 `.txt` 文档的命令行搜索系统。程序读取文档、规范化词元并建立倒排索引。搜索时从索引获取候选文档，对匹配项计算相关性分数，再显示前 K 条结果。用户可以查看统计信息并导出报告。

本 README 记录当前开发计划。实际构建命令、可执行文件名称、语料配置方式和导出路径将在代码集成后补充。

## 功能范围

| 课程部分 | 计划实现 |
| --- | --- |
| Part 1 · Document Input and File Processing | 读取一组 `.txt` 文件，分配唯一 `doc_id`，保留文件名。课程语料规模至少为 50 篇文档、总计 100,000 词，除非课程另有指定。 |
| Part 2 · Tokenization and Text Normalization | 统一大小写，按约定处理标点和分隔符，忽略空词元。文档和查询使用相同的规范化规则。 |
| Part 3 · Inverted Index | 建立 `term → [(doc_id, frequency), ...]` 的映射，支持按词查找和释放索引内存。 |
| Parts 4–5 · Search and Relevance Ranking | 支持单词和多词查询，找出至少命中一个查询词的文档，按确定性的相关性分数降序返回 Top K，同分时按固定规则排序。评分公式和同分规则待确认。 |
| Part 6 · Statistics and Reporting | 显示文档数、总词元数、不同词项数、每篇文档的统计和索引 posting 数，支持导出搜索结果或统计。 |
| Parts 7–8 · Menu and Robustness | 提供加载、建索引、搜索、查看统计、导出和退出等菜单操作，处理缺失或不可读文件、空文档、空查询、无匹配及非法输入。 |
| Part 9 · Persistent Index | 课程推荐项，待小组确认。若采用，支持保存和重新加载索引，并说明磁盘文件格式。 |

## 小组分工与模块对接

| 成员 | 负责范围 | 交付与对接 |
| --- | --- | --- |
| A | Part 3，若采用则负责 Part 9 | 实现 `add_term` 和 `lookup`。从 D 接收 `(term, doc_id)`，向 B 返回 `(doc_id, frequency)` 列表，向 C/D 提供不同词项数和 posting 数。若采用 Part 9，再实现 `save_index` 和 `load_index`。 |
| B | Parts 4–5 | 从 D 接收查询和 K，复用 D 的分词器，通过 A 的索引取得候选文档。计算分数、处理同分并向 C/D 返回排序结果。 |
| C | Part 1，与 D 合作完成 Part 6 | 加载文件、分配 `doc_id`，向 D 提供 `(doc_id, text)`。负责导出，并使用 `doc_id` 查找文件名。 |
| D | Parts 2、7，与 C 合作完成 Part 6 | 分词并把规范化词项传给 A。负责菜单和显示，调用 B 的搜索功能并展示结果及统计。 |

Part 8 由各模块在自己的输入和资源边界处理，并在联调时验证。posting 数按不同的 `(term, doc_id)` 对计数，同一词在同一文档重复出现时累加 `frequency`。联调前确认共享头文件、错误返回和内存所有权。

## 计划操作流程

1. 加载文本语料并构建倒排索引。
2. 在搜索菜单输入关键词和 K，查看按分数排列的文件名和结果。
3. 查看语料和索引统计，按需导出结果或统计报告。

## 测试与评估

- 用小语料核对词频和 posting 数。例如在一篇文档中写入 `Energy, energy!`，另一篇写入 `energy solar`，检查 `energy` 有两条 posting，对应词频分别为 2 和 1。
- 检查大小写、标点、重复空格、重复查询词、同分结果、K 大于匹配数、空输入、无匹配及不可读文件。
- 用 20 Newsgroups 子集开发，用 Cranfield 子集及其相关性标注验证检索质量。按 Moodle 发布的语料和查询集运行最终 benchmark。
- 记录建索引时间、查询延迟和索引规模，按评估方案记录 Precision@K、Recall@K 或 MRR。可在同一语料和查询集上比较线性扫描与索引检索，并把实测结果写入 Final Report。

## 课程交付材料

- 程序可执行文件、C 源代码及运行所需文件。
- Git 提交历史与仓库链接。
- Engineering Evidence Log、AI Usage Log 和 Project Final Report，分别使用课程提供的模板。
- 每位成员的阶段贡献视频，以及小组最终演示视频。提交安排以 Moodle 为准。
