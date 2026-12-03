#include "persistent_index.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define SIGNATURE "IRINDEX 1"
#define TERM_BYTES 256  /* tokenizer.c stores up to 255 bytes per term */

static int write_snapshot(FILE *out, const InvertedIndex *index,
                          const IndexCollection *c) {
    if (c->fileCount < 0 || c->fileCount > MAX_FILES ||
        c->documentCount < 0 || c->documentCount > c->fileCount ||
        index->term_count < 0 || index->posting_count < index->term_count ||
        c->collectionTotal < index->posting_count) return 0;
    if (fprintf(out, "%s\n%d %d %ld %d %d\n", SIGNATURE, c->fileCount,
                c->documentCount, c->collectionTotal, index->term_count,
                index->posting_count) < 0) return 0;

    for (int i = 0; i < c->fileCount; ++i)
        if (fprintf(out, "%s\n", c->filenames[i]) < 0) return 0;
    for (int i = 0; i < c->documentCount; ++i)
        if (fprintf(out, "%s\n", c->indexedFiles[i]) < 0) return 0;

    for (const TermNode *term = index->terms; term; term = term->next) {
        if (fprintf(out, "%s\n", term->word) < 0) return 0;
        for (const Posting *p = term->postings; p; p = p->next) {
            if (p->frequency <= 0 || p->frequency > remaining_tokens) return 0;
            remaining_tokens -= p->frequency;
        }
        if (fputs(".\n", out) == EOF) return 0;
    }
    return remaining_tokens == 0;
}

int save_index(const char *path, const InvertedIndex *index, const IndexCollection *c) {
    if (!path || !*path || !index || !c) return 0;
    size_t size = strlen(path) + sizeof(".tmp99");
    char *temp = malloc(size);
    if (!temp) return 0;

    /* Open exclusively alongside the destination, so a failed write is isolated. */
    FILE *out = NULL;
    for (int i = 0; i < 100; ++i) {
        snprintf(temp, size, "%s.tmp%d", path, i);
        out = fopen(temp, "wbx");
        if (out || errno != EEXIST) break;
    }
    if (!out) {
        free(temp);
        return 0;
    }

    int ok = write_snapshot(out, index, c);
    if (fclose(out) != 0) ok = 0;
    if (ok) {
#ifdef _WIN32
        ok = MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING) != 0;
#else
        ok = rename(temp, path) == 0;
#endif
    }
    if (!ok) remove(temp);
    free(temp);
    return ok;
}

/* Require a complete LF- or CRLF-terminated line, including the last record. */
static int read_line(FILE *in, char *line, size_t capacity) {
    size_t used = 0;
    int ch;
    while ((ch = fgetc(in)) != EOF) {
        if (ch == '\r') {
            if (fgetc(in) != '\n') return 0;
            ch = '\n';
        }
        if (ch == '\n') {
            line[used] = '\0';
            return 1;
        }
        if (ch == 0 || used == capacity - 1) return 0;
        line[used++] = (char)ch;
    }
    return 0;
}

static int read_numbers(const char *line, long values[], int count) {
    for (int i = 0; i < count; ++i) {
        char *end;
        if (*line < '0' || *line > '9') return 0;
        errno = 0;
        values[i] = strtol(line, &end, 10);
        if (errno == ERANGE) return 0;
        if (i == count - 1) return *end == '\0';
        if (*end != ' ') return 0;
        line = end + 1;
    }
    return 0;
}

static int read_paths(FILE *in, char paths[][MAX_PATH_LENGTH], int count) {
    for (int i = 0; i < count; ++i) {
        if (!read_line(in, paths[i], MAX_PATH_LENGTH) || !paths[i][0]) return 0;
    }
    return 1;
}

static int read_snapshot(FILE *in, InvertedIndex *index, IndexCollection *c) {
    char line[TERM_BYTES];
    long counts[5];
    if (!read_line(in, line, sizeof line) || strcmp(line, SIGNATURE) != 0 ||
        !read_line(in, line, sizeof line) || !read_numbers(line, counts, 5)) return 0;
    if (counts[0] > MAX_FILES || counts[1] > counts[0] ||
        counts[3] > counts[4] || counts[4] > INT_MAX || counts[4] > counts[2]) return 0;

    c->fileCount = (int)counts[0];
    c->documentCount = (int)counts[1];
    c->collectionTotal = counts[2];
    if (!read_paths(in, c->filenames, c->fileCount) ||
        !read_paths(in, c->indexedFiles, c->documentCount)) return 0;

    /* build_index assigns IDs in file-list order, skipping unreadable files. */
    int listed = 0;
    for (int i = 0; i < c->documentCount; ++i) {
        while (listed < c->fileCount && strcmp(c->filenames[listed], c->indexedFiles[i]))
            ++listed;
        if (listed == c->fileCount) return 0;
        ++listed;
    }

    TermNode **next_term = &index->terms;
    long remaining_tokens = c->collectionTotal;
    while (index->term_count < counts[3]) {
        if (!read_line(in, line, sizeof line) || !line[0] ||
            index_lookup(index, line)) return 0;
        TermNode *term = calloc(1, sizeof *term);
        if (!term) return 0;
        *next_term = term;  /* index_free now owns the partially read term */
        term->word = malloc(strlen(line) + 1);
        if (!term->word) return 0;
        strcpy(term->word, line);
        ++index->term_count;
        next_term = &term->next;

        unsigned char seen[MAX_FILES] = {0};
        Posting **next_posting = &term->postings;
        for (;;) {
            long fields[2];
            if (!read_line(in, line, sizeof line)) return 0;
            if (strcmp(line, ".") == 0) break;
            if (!read_numbers(line, fields, 2) || fields[0] >= c->documentCount ||
                seen[fields[0]] || fields[1] == 0 || fields[1] > INT_MAX ||
                fields[1] > remaining_tokens || index->posting_count >= counts[4]) return 0;
            Posting *p = malloc(sizeof *p);
            if (!p) return 0;
            p->doc_id = (int)fields[0];
            p->frequency = (int)fields[1];
            p->next = NULL;
            *next_posting = p;
            next_posting = &p->next;
            seen[p->doc_id] = 1;
            remaining_tokens -= p->frequency;
            ++index->posting_count;
        }
        if (!term->postings) return 0;
    }
    return remaining_tokens == 0 &&
        index->posting_count == counts[4] &&
        fgetc(in) == EOF && !ferror(in);
}

int load_index(const char *path, InvertedIndex *index, IndexCollection *c) {
    if (!path || !*path || !index || !c) return 0;
    FILE *in = fopen(path, "rb");
    if (!in) return 0;

    InvertedIndex loaded;
    index_init(&loaded);
    IndexCollection *metadata = calloc(1, sizeof *metadata);
    int ok = metadata && read_snapshot(in, &loaded, metadata);
    if (fclose(in) != 0) ok = 0;
    if (ok) {
        index_free(index);
        *index = loaded;
        *c = *metadata;
    } else {
        index_free(&loaded);
    }
    free(metadata);
    return ok;
}
/*

王Part 4 → Part 3：index_lookup()

和王重点对三件事:
1. Part 1：确认 doc_id 怎么分配
如果list里第一篇打不开，第二篇成功，那第二篇的 doc_id 是 0 还是 1？
答案是 0(part9),对面是否一样：

`filenames` 保留完整清单，`indexedFiles` 只保留成功的文件，并按原顺序从 0 连续编号。
还要确认她读到的path和count，最后怎么交给menu使用的那份 IndexCollection。
如果她有自己的 struct，需要在集成处把字段对应起来。

====================================
2. Part 4：(k2)
把lookup 接口给她
调用 index_lookup(&invertedIndex, term)，会得到 const Posting *
沿着 next 可以读每条记录的 doc_id 和 frequency，
查不到会return NULL。”这条 posting list 由你的 index 管理，
王只read。只要她查询的是menu当前使用的 invertedIndex，
新建的和从文件加载的都能用同一套 query 代码。
*term 要小写，不然查不到

====================================
3. Part 6：(k3)
确认她的统计页面到底显示哪些字段。
现在保存了fileCount、`documentCount`、`collectionTotal`、`term_count` 和 posting_count
特别问一句：restart后，还需显示每篇document自己的 totalTerms 或 uniqueTerms 吗？

::当前的 snapshot 保存了 collection 汇总，没有单独保存每篇的这两个字段
如果她要显示，就一起决定由 Part 6 从 posting list 统计，还是由 Part 9 把它们也存下来。
组会上可以直接用一个例子联调：清单第一篇打不开，第二篇内容是 energy energy。 按你当前的约定，王的统计应该显示清单 2 篇、成功 1 篇、总 token 2 个；查询 energy 应该返回 doc_id = 0、`frequency = 2`，并显示第二篇的文件名。保存、重启、加载后再跑一次，最容易发现接口有没有接对

*/