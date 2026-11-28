#include "tokenizer.h"
#include "document.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdint.h>

// split the text into individual words
int tokenize_text(const char *text, TokenConsumer consume, void *context) {
    if(!text || !consume)return 0;
    char word[256];
    size_t n=0;
    for(;;++text){
        unsigned char ch=(unsigned char)*text;
        if(isalnum(ch)){

            // check the word length to avoid overflow
            if(n == sizeof word - 1)return 0;
             // change the letter to lowercase
            word[n++]=(char)tolower(ch);
        }
        else if(n){word[n]=0;
            if(!consume(word,context))return 0;n=0;}  // Send word to callback function
        if(!ch)break;
    }
    return 1;
}

// store the words and count the total tokens number
typedef struct {char **words;size_t count;long total;
}
 Words;  

// collect words and avoid save words multiple
static int collect(const char *word,void *context){
    Words *w=context;if(w->total==LONG_MAX)return 0;++w->total;
    for(size_t i=0;i<w->count;i++)if(!strcmp(word,w->words[i]))return 1;
    if(w->count>=SIZE_MAX/sizeof(char*)-1)return 0;

    // sand memory for a each word
    char *copy=malloc(strlen(word)+1);
    if(!copy)return 0;
    strcpy(copy,word);

    char **grown=realloc(w->words,(w->count+1)*sizeof *grown);
    if(!grown){
        free(copy);
        return 0;}
        w->words=grown;
        w->words[w->count++]=copy;
        return 1;
}

// Free the memory 
void query_terms_free(char **terms,size_t count){
    for(size_t i=0;i<count;i++)free(terms[i]);
    free(terms);
}

//Split the search query into separate terms
int tokenize_query(const char *text,char ***terms,size_t *count){
    if(!terms||!count)return 0;
    *terms=NULL;
    *count=0;
    Words w={0};

    //use tokenize_text to solve the query
    if(!tokenize_text(text,collect,&w)){
        query_terms_free(w.words,w.count);
        return 0;
    }
    *terms=w.words;
    *count=w.count;
    return 1;
}


int analyzeFile(const char *filename,TokenStats *stats){
    if(!stats)return 0;
    *stats=(TokenStats){0};
    Document d={0};
    Words w={0};
    if(document_load(&d,filename,0))return 0;

    // tokenize the document text
    int ok=tokenize_text(d.text,collect,&w);
    document_free(&d);
    if(ok && w.count<=(size_t)LONG_MAX){
        stats->totalTerms=w.total;
        stats->uniqueTerms=(long)w.count;
    }else ok=0;
    query_terms_free(w.words,w.count);
    return ok;
}
