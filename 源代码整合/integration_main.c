/* Integration harness, not D's final menu/ranking implementation. */
#include "collection.h"
#include "query.h"
#include "ranking.h"
#include "report.h"
#include "tokenizer.h"
#include "persistent_index.h"
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* Temporary bridge: mirror D's alphanumeric/lowercase/255-byte truncation
   rule, emitting each token to A. Original D files remain unchanged. */
static int index_text(InvertedIndex *index, const char *text, int id) {
    char word[256]; size_t n=0;
    for (;;) {
        unsigned char ch=(unsigned char)*text;
        if (isalnum(ch)) { if(n<255) word[n++]=(char)tolower(ch); }
        else if(n) { word[n]='\0'; if(!index_add(index,word,id))return 0; n=0; }
        if(!ch)break;
        ++text;
    }
    return 1;
}
static int show_query(const InvertedIndex *index, const IndexCollection *meta,
                      const char **terms, size_t count) {
    QueryResults r={0};
    if(query_collect(index,terms,count,&r))return 0;
    for(size_t i=0;i<r.count;i++) {
        int id=r.matches[i].doc_id;
        if(id<0 || id>=meta->documentCount){query_results_free(&r);return 0;}
        printf("Document %d | %s | matched=%zu",id,meta->indexedFiles[id],r.matches[i].matched_terms);
        for(size_t j=0;j<count;j++)printf(" | %s=%d",terms[j],r.matches[i].term_frequencies[j]);
        puts("");
    }
    if(!r.count)puts("No matching documents.");
    SearchResult ranked[MAX_FILES];
    int ranked_count=rank_documents(&r,ranked,MAX_FILES);
    if(ranked_count<0){query_results_free(&r);return 0;}
    sort_results(ranked,ranked_count);
    /* Demo limit only: final menu should supply the user's K. */
    int shown=ranked_count<5?ranked_count:5;
    printf("RANKED TOP %d (score=sum of query term frequencies):\n",shown);
    for(int i=0;i<shown;i++) {
        int id=ranked[i].doc_id;
        if(id<0 || id>=meta->documentCount){query_results_free(&r);return 0;}
        printf("%d. Document %d | score=%ld | %s\n",i+1,id,ranked[i].score,meta->indexedFiles[id]);
    }
    query_results_free(&r);return 1;
}
int main(int argc,char **argv) {
    if(argc<3){fprintf(stderr,"Usage: %s MANIFEST lower_case_unique_term [...]\n",argv[0]);return 1;}
    DocumentCollection docs;collection_init(&docs);
    InvertedIndex index;index_init(&index);
    IndexCollection *meta=calloc(1,sizeof *meta);
    DocumentStats *stats=NULL; int status=1;size_t failed=0;
    if(!meta)goto done;
    int loaded=collection_load_manifest(&docs,argv[1],&failed);
    if(loaded<0 || docs.count>MAX_FILES || docs.count+failed>MAX_FILES)goto done;
    stats=calloc(docs.count?docs.count:1,sizeof *stats);if(!stats)goto done;
    /* Full raw list is reconstructed with the SAME manifest-relative path rule.
       Reject duplicates/oversized paths rather than silently changing IDs. */
    FILE *f=fopen(argv[1],"r");if(!f)goto done;
    char line[4096];
    while(fgets(line,sizeof line,f)) {
        if(!strchr(line,'\n')&&!feof(f)){fclose(f);goto done;}
        line[strcspn(line,"\r\n")]=0;
        char *entry=line;
        if(meta->fileCount==0 && strncmp(entry,"\xEF\xBB\xBF",3)==0)entry+=3;
        char *nonblank=entry;while(isspace((unsigned char)*nonblank))nonblank++;
        if(!*nonblank)continue;
        const char *slash=strrchr(argv[1],'/');
        size_t prefix=entry[0]=='/'?0:(slash?(size_t)(slash-argv[1])+1:0);
        if(meta->fileCount>=MAX_FILES || prefix+strlen(entry)>=MAX_PATH_LENGTH){fclose(f);goto done;}
        char *dest=meta->filenames[meta->fileCount++];
        memcpy(dest,argv[1],prefix);strcpy(dest+prefix,entry);
    }
    int read_error=ferror(f);fclose(f);if(read_error)goto done;
    meta->documentCount=(int)docs.count;
    for(size_t i=0;i<docs.count;i++) {
        const Document *doc=&docs.documents[i];TokenStats t;
        if(strlen(doc->filename)>=MAX_PATH_LENGTH || !analyzeFile(doc->filename,&t))goto done;
        if(!index_text(&index,doc->text,doc->doc_id))goto done;
        long total=0,unique=0;
        for(const TermNode *w=index.terms;w;w=w->next)
            for(const Posting *p=w->postings;p;p=p->next)
                if(p->doc_id==doc->doc_id){total+=p->frequency;unique++;}
        if(total!=t.totalTerms || unique!=t.uniqueTerms){fprintf(stderr,"Tokenizer mismatch\n");goto done;}
        stats[i]=(DocumentStats){(size_t)total,(size_t)unique};
        if(meta->collectionTotal>LONG_MAX-total)goto done;
        meta->collectionTotal+=total;strcpy(meta->indexedFiles[i],doc->filename);
    }
    printf("Listed=%d | loaded=%d | failed=%zu | tokens=%ld\n",meta->fileCount,meta->documentCount,failed,meta->collectionTotal);
    CollectionStats summary={(size_t)meta->documentCount,(size_t)meta->collectionTotal,(size_t)index.term_count,(size_t)index.posting_count};
    if(collection_export_statistics(&docs,stats,docs.count,"build/documents.csv") ||
       report_save_statistics("build/summary.csv",&summary))goto done;
    puts("BEFORE SAVE:");if(!show_query(&index,meta,(const char **)(argv+2),(size_t)argc-2))goto done;
    if(!save_index("build/index.snapshot",&index,meta))goto done;
    index_free(&index);memset(meta,0,sizeof *meta);
    if(!load_index("build/index.snapshot",&index,meta))goto done;
    puts("AFTER RELOAD:");if(!show_query(&index,meta,(const char **)(argv+2),(size_t)argc-2))goto done;
    puts("PASS: loading, tokenizer counts, indexing, query, ranking, CSV, save/reload.");status=0;
done:
    if(status)fputs("Integration check failed.\n",stderr);
    free(stats);free(meta);index_free(&index);collection_free(&docs);return status;
}
