#include <stdio.h>
#include "collection.h"
#include "query.h"
#include "ranking.h"
#include "report.h"
#include "tokenizer.h"
#include "persistent_index.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
    DocumentCollection docs;
    InvertedIndex index;
    IndexCollection meta;
    DocumentStats *stats;  //dynamic allocation malloc() and realloc() 
    int ready;
} App;

static void clear(App *a){
    collection_free(&a->docs);
    index_free(&a->index);
    free(a->stats);  //free attay
    memset(a,0,sizeof *a);
}

//Consume an entire input line; never leave an oversized suffix for a menu choice. */
static int line_read(FILE *f,char *s,size_t cap){
    if(!fgets(s,(int)cap,f))return 0;
    if(!strchr(s,'\n')&&!feof(f)){
        int c;
        while((c=fgetc(f))!='\n'&&c!=EOF){}return -1;
    }
    s[strcspn(s,"\r\n")]=0;
    return 1;
}

static int ask(const char *prompt,char *s,size_t cap){
    printf("%s",prompt);
    fflush(stdout);
    return line_read(stdin,s,cap);
}
static int number(const char *s,long lo,long hi,long *n){
    char *end;
    errno=0;
    long v=strtol(s,&end,10);
    if(end==s||errno)
    return 0;
    while(isspace((unsigned char)*end))end++;
    if(*end||v<lo||v>hi)
    return 0;
    *n=v;
    return 1;
}
static int resolve(const char *manifest,const char *entry,char *out){
    const char *slash=strrchr(manifest,'/'),*back=strrchr(manifest,'\\');
    if(back&&(!slash||back>slash))slash=back;
    int absolute=entry[0]=='/'||entry[0]=='\\'||(isalpha((unsigned char)entry[0])&&entry[1]==':');
    size_t prefix=absolute?0:(slash?(size_t)(slash-manifest)+1:0);
    if(prefix+strlen(entry)>=MAX_PATH_LENGTH)return 0;
    memcpy(out,manifest,prefix);strcpy(out+prefix,entry);
    return 1;
}
typedef struct {InvertedIndex *index;int id;} Sink;
static int add_token(const char *word,void *ctx){Sink *s=ctx;return index_add(s->index,word,s->id);}

static int derive_stats(App *a){
  long total = 0;
  //check the document count
  if(a->meta.documentCount < 0){
    return 0;
  }
  //free old statistics
  free(a->stats);
     a->stats = NULL;

     //create new statistics array
      if (a->meta.documentCount > 0){
         a->stats = calloc(
            a->meta.documentCount,
            sizeof(DocumentStats)
        );
          if (a->stats == NULL) {
            return 0;
      }
}

//count each documetn trem
 for (const TermNode *w = a->index.terms; w; w = w->next){
    for (const Posting *p = w->postings; p; p = p->next){
         if (p->doc_id < 0 ||
                p->doc_id >= a->meta.documentCount ||
                p->frequency <= 0 ||
                total > LONG_MAX - p->frequency){
                    return 0;
                }
             a->stats[p->doc_id].total_terms += (size_t)p->frequency;
            a->stats[p->doc_id].unique_terms++;

            total += p->frequency;   
    }
 }
  a->meta.collectionTotal = total;

    return 1;
}

static int build(App *a,const char *path){
    App *fresh=calloc(1,sizeof *fresh);
    if(!fresh)
    return 0;
    FILE *f=fopen(path,"r");
    if(!f){
        free(fresh);
        return 0;
    }
    char entry[4096];
    int rc,ok=1,first=1,skipped=0;
    while((rc=line_read(f,entry,sizeof entry))!=0){
        if(rc<0){
            ok=0;
            break;
        }
        char *s=entry;
        if(first&&strncmp(s,"\xEF\xBB\xBF",3)==0)s+=3;
        first=0;
        char *check=s;
        while(isspace((unsigned char)*check))check++;
        if(!*check)
        continue;
        if(fresh->meta.fileCount==MAX_FILES){
            ok=0;
            break;
        }
        char *dest=fresh->meta.filenames[fresh->meta.fileCount];
        if(!resolve(path,s,dest)){
            ok=0;
            break;
        }
        fresh->meta.fileCount++;
        if(collection_add(&fresh->docs,dest)){
            skipped++;
            continue;
        }
        int id=(int)fresh->docs.count-1;
        Sink sink={&fresh->index,id};
        if(!tokenize_text(fresh->docs.documents[id].text,add_token,&sink)){
            ok=0;
            break;
        }
        strcpy(fresh->meta.indexedFiles[id],dest);
    }

    if(ferror(f))ok=0;
    fclose(f);
    fresh->meta.documentCount=(int)fresh->docs.count;
    if(ok){
        ok=derive_stats(fresh);
    }
    if(ok){
        fresh->ready=1;
        clear(a);
        *a=*fresh;
        printf("Loaded: %d; skipped: %d; tokens: %ld\n",a->meta.documentCount,skipped,a->meta.collectionTotal);
    }
    else clear(fresh);
    free(fresh);
    return ok;
}

static int restore(App *a,const char *path){
    App *fresh=calloc(1,sizeof *fresh);
    if(!fresh)return 0;
    int ok=load_index(path,&fresh->index,&fresh->meta);
    long saved=fresh->meta.collectionTotal;
    if(ok){
        ok=derive_stats(fresh);

        if(ok && saved != fresh->meta.collectionTotal){
            ok = 0;
        }
    }
    if(ok){
        fresh->docs.documents=calloc((size_t)fresh->meta.documentCount+1,sizeof(Document));
        if(!fresh->docs.documents)
        ok=0;
        else 
        for(int i=0;i<fresh->meta.documentCount;i++){
            Document *d=&fresh->docs.documents[i];
            d->doc_id=i;
            d->filename=malloc(strlen(fresh->meta.indexedFiles[i])+1);
            if(!d->filename){
                ok=0;
                break;
            }
            strcpy(d->filename,fresh->meta.indexedFiles[i]);
            fresh->docs.count++;
        }
        fresh->docs.capacity=fresh->docs.count;
    }

    if(ok){
        fresh->ready=1;
        clear(a);
        *a=*fresh;
        puts("Index restored; original documents were not read.");
    }else 
    clear(fresh);
    free(fresh);
    return ok;
}

static CollectionStats summary(const App *a){
    return(CollectionStats){
        (size_t)a->meta.documentCount,(size_t)a->meta.collectionTotal,(size_t)a->index.term_count,(size_t)a->index.posting_count
    };
}
static void statistics(const App *a){
    printf("Listed=%d | documents=%d | tokens=%ld | unique=%d | postings=%d\n",
        a->meta.fileCount,
        a->meta.documentCount,
        a->meta.collectionTotal,
        a->index.term_count,
        a->index.posting_count);
        if (a->meta.documentCount > 0 && a->stats == NULL) {
        puts("Statistics are not available.");
        return;
    }
    //show every document statistics
    for(int i=0;i<a->meta.documentCount;i++){
    printf("Document %d | %s | total=%zu | unique=%zu\n",
        i,
        a->meta.indexedFiles[i],
        a->stats[i].total_terms,
        a->stats[i].unique_terms);
    }
}

static void search(const App *a){
    char input[4096];
    char **terms=NULL;
    size_t count=0;
    QueryResults q={0};
    SearchResult *results = NULL;
    int rc=ask("Query: ",input,sizeof input);if(rc!=1){
        puts("Query missing or too long.");
        return;
    }

    if(!tokenize_query(input,&terms,&count)){
        puts("Cannot tokenize query: allocation failure or a word exceeds 255 bytes.");
        return;
    }

    if(!count){
        puts("Empty query: enter letters or numbers.");
        goto done;
    }

    long k;
    for(;;){
        rc=ask("TOP K: ",input,sizeof input);
        if(rc==0)
        goto done;
        if(rc==1&&number(input,1,INT_MAX,&k))
        break;
        puts("Invalid K.");
    }

    if(query_collect(&a->index,(const char **)terms,count,&q)){
        puts("Query failed.");
        goto done;
    }
    int n=rank_documents(&q,&results);
    if(n<0){

        puts("Ranking failed.");
        goto done;
    }
    sort_results(results,n);
    if(!n){
        puts("No matching documents.");
        goto done;
    }
    int shown=n<k?n:(int)k;
    printf("Top %d of %d matches:\n",shown,n);
    printf("Distinct query terms: %zu\n",count);
    for(size_t j=0;j<count;j++) {
        size_t matched_docs=0;
        long long occurrences=0;
        for(size_t row=0;row<q.count;row++) {
            int frequency=q.matches[row].term_frequencies[j];
            if(frequency>0){
                matched_docs++;
                occurrences+=frequency;
            }
        }
        printf("Term %s | matching documents=%zu | total occurrences=%lld\n",terms[j],matched_docs,occurrences);
    }

    for(int i=0;i<shown;i++) {
        int id=results[i].doc_id;
        const QueryMatch *match=NULL;
        for(size_t row=0;row<q.count;row++)
        if(q.matches[row].doc_id==id){
            match=&q.matches[row];
            break;
        }
        if(!match)
        continue;
        printf("%d. Document %d | score=%ld | matched query terms=%zu | %s\n",i+1,id,results[i].score,match->matched_terms,a->meta.indexedFiles[id]);
        for(size_t j=0;j<count;j++)
        printf("   %s: %d\n",terms[j],match->term_frequencies[j]);
        printf("   Document total terms=%zu | unique terms=%zu\n",a->stats[id].total_terms,a->stats[id].unique_terms);
    }
        done:
        free(results);
        query_results_free(&q);
        query_terms_free(terms,count);
}

//main function of task 7
int main(void){
    App *a=calloc(1,sizeof *a);
    if(!a)return 1;
    char input[4096];
    long choice;

    // show the program title
    puts("Document Search Engine");
    for(;;){

        //show the main meun
        puts("\n1 Load collection + build index\n2 Search\n3 Statistics\n4 Export statistics CSV\n5 Save index\n6 Load saved index\n0 Exit");

        //let user choice freely
        int rc=ask("Choice: ",input,sizeof input);
        if(!rc)break;

        // check whether the menu choice is valid
        if(rc<0||!number(input,0,6,&choice)){
            puts("Invalid menu choice.");
            continue;
        }
        if(!choice)
        break;

        // check collection and index is ready or not
        if(choice!=1&&choice!=6&&!a->ready){
           puts("Load a collection or saved index first.");
            continue; 
        }

        //build the index
        if(choice==1){
            if(ask("Manifest path (Enter = manifest.txt): ",input,sizeof input)!=1)
            continue;
            if(!*input)strcpy(input,"manifest.txt");
            if(!build(a,input))
            puts("Build failed; previous index kept. Check paths, 200-file limit, and words exceeding 255 bytes.");

            //call the search function
        }else if(choice==2)search(a);

        //show the collection data
        else if(choice==3)statistics(a);

        //snad to SCV file
        else if(choice==4){
            CollectionStats s=summary(a);
            if(report_save_statistics("summary.csv",&s)||collection_export_statistics(&a->docs,a->stats,a->docs.count,"documents.csv"))
            puts("Export failed.");
            else 
            puts("Saved summary.csv and documents.csv.");

            //save
        }else{
            if(ask("Snapshot path (Enter = index.snapshot): ",input,sizeof input)!=1)
            continue;
            if(!*input)strcpy(input,"index.snapshot");

            // save the index when choice is 5
            if(choice==5)puts(save_index(input,&a->index,&a->meta)?"Index saved.":"Save failed.");

            else if(!restore(a,input))
            puts("Load failed; previous index kept.");
        }
    }
    //free memory and save the program
    clear(a);
    free(a);
    puts("Goodbye.");
    return 0;
}
