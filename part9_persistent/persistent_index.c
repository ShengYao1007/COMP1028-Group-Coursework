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
#define TERM_BYTES 256

//将path、term和posting按snapshot格式写入文件
static int write_snapshot(FILE *out, const InvertedIndex *index, const IndexCollection *c) {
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


    long remaining_tokens = c->collectionTotal;
    for (const TermNode *term = index->terms; term; term = term->next) {
        if (fprintf(out, "%s\n", term->word) < 0) return 0;
        for (const Posting *p = term->postings; p; p = p->next) {
            if (p->frequency <= 0 || p->frequency > remaining_tokens) return 0;
            remaining_tokens -= p->frequency;
            if (fprintf(out, "%d %d\n", p->doc_id, p->frequency) < 0) return 0;
        }
        if (fputs(".\n", out) == EOF) return 0;
    }
    return remaining_tokens == 0;
}

//先写入临时文件，写完并成功关闭后再替换正式 snapshot
int save_index(const char *path, const InvertedIndex *index, const IndexCollection *c) {
    if (!path || !*path || !index || !c) return 0;
    size_t size = strlen(path) + sizeof(".tmp99");
    char *temp = malloc(size);
    if (!temp) return 0;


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

//读取完整的一行，支持LF和CRLF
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

//解析一行用space分隔的非负整数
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

//逐行读取文件路径，遇到empty path return 1
static int read_paths(FILE *in, char paths[][MAX_PATH_LENGTH], int count) {
    for (int i = 0; i < count; ++i) {
        if (!read_line(in, paths[i], MAX_PATH_LENGTH) || !paths[i][0]) return 0;
    }
    return 1;
}

//读取 snapshot的header和路径，重建term和posting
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
        *next_term = term;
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

    return remaining_tokens == 0 && index->posting_count == counts[4] &&
        fgetc(in) == EOF && !ferror(in);
}

//先加载到临时 index，校验成功后再替换当前 index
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
