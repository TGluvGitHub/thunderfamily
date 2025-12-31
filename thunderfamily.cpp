#include <gba.h>
#include <string.h>
#include <stdio.h>

#define MAX_CATS 50
#define MAX_MATES 4
#define MAX_KITS 4
#define FONT_WIDTH 8
#define FONT_HEIGHT 8
#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 160
#define MAX_SEARCH 16

struct Cat {
    char name[16];
    int numMates;
    Cat* mates[MAX_MATES];
    int numKits;
    Cat* kits[MAX_KITS];
    bool expanded;

    void addMate(Cat* mate) { if(numMates<MAX_MATES) mates[numMates++] = mate; }
    void addKit(Cat* kit) { if(numKits<MAX_KITS) kits[numKits++] = kit; }
};

Cat catList[MAX_CATS];
int numCats = 0;
Cat* currentSelection = nullptr;
Cat* visibleCats[MAX_CATS];
int numVisibleCats = 0;
int scrollY = 0;

bool searching = false;
char searchName[MAX_SEARCH];
int searchLength = 0;

// Simple 8x8 font A-Z (same as before)
const unsigned char font[26][8] = { /* same as previous code */ };

void putPixel(int x,int y,u16 color){ if(x>=0&&x<240&&y>=0&&y<160) MODE3_FB[y][x]=color; }

void drawChar(int x,int y,char c,u16 color){
    if(c<'A'||c>'Z') return;
    const unsigned char* bitmap=font[c-'A'];
    for(int dy=0;dy<8;dy++){
        unsigned char row=bitmap[dy];
        for(int dx=0;dx<8;dx++){
            if(row&(1<<(7-dx))) putPixel(x+dx,y+dy,color);
        }
    }
}

void drawText(int x,int y,const char* text,u16 color){
    while(*text){ drawChar(x,y,*text,color); x+=FONT_WIDTH; text++; }
}

void drawPaw(int x,int y,u16 color){ 
    putPixel(x+2,y,color); putPixel(x+5,y,color);
    putPixel(x+1,y+1,color); putPixel(x+3,y+1,color); putPixel(x+5,y+1,color);
    putPixel(x+2,y+2,color); putPixel(x+3,y+2,color); putPixel(x+4,y+2,color);
}

void flattenTree(Cat* cat){
    visibleCats[numVisibleCats++]=cat;
    if(cat->expanded) for(int i=0;i<cat->numKits;i++) flattenTree(cat->kits[i]);
}

int drawTree(Cat* cat,int x,int y,int level=0){
    u16 color=(cat==currentSelection)? RGB5(31,31,0):RGB5(31,31,31);

    if(y-scrollY>=0 && y-scrollY<FONT_HEIGHT){
        // Highlight selected cat
        if(cat==currentSelection){
            for(int i=0;i<FONT_HEIGHT;i++)
                for(size_t j=0;j<strlen(cat->name)*FONT_WIDTH;j++)
                    putPixel(x+j-2,y+i-1-scrollY,RGB5(8,8,8));
        }

        // Draw cat name
        drawText(x+level*10,y-scrollY,cat->name,color);

        // Draw mates names after the cat
        int offset = x+level*10+strlen(cat->name)*FONT_WIDTH+2;
        for(int i=0;i<cat->numMates;i++){
            drawText(offset,y-scrollY,cat->mates[i]->name,RGB5(0,31,0));
            offset += strlen(cat->mates[i]->name)*FONT_WIDTH + 4;
        }

        // Draw kits paw icons
        for(int i=0;i<cat->numKits;i++)
            drawPaw(offset + i*10,y-scrollY,RGB5(31,0,0));
    }

    int startY=y+FONT_HEIGHT+2;
    if(cat->expanded)
        for(int i=0;i<cat->numKits;i++)
            startY=drawTree(cat->kits[i],x,startY,level+1);

    return startY;
}

void initCats(){
    Cat* firestar=&catList[numCats++];
    strcpy(firestar->name,"FIRESTAR"); firestar->numMates=0; firestar->numKits=0; firestar->expanded=true;

    Cat* sandstorm=&catList[numCats++];
    strcpy(sandstorm->name,"SANDSTORM"); sandstorm->numMates=0; sandstorm->numKits=0; sandstorm->expanded=true;

    firestar->addMate(sandstorm);

    Cat* kit1=&catList[numCats++];
    strcpy(kit1->name,"LEAFPAW"); kit1->numMates=0; kit1->numKits=0; kit1->expanded=false;
    firestar->addKit(kit1);

    Cat* kit2=&catList[numCats++];
    strcpy(kit2->name,"TIGERPET"); kit2->numMates=0; kit2->numKits=0; kit2->expanded=false;
    firestar->addKit(kit2);

    currentSelection=firestar;
}

Cat* searchCat(const char* name){
    for(int i=0;i<numCats;i++){
        if(strncmp(catList[i].name,name,strlen(name))==0) return &catList[i];
    }
    return nullptr;
}

int main(){
    REG_DISPCNT=MODE_3|BG2_ON;
    initCats();

    while(1){
        VBlankIntrWait();
        scanKeys();
        u16 keys=keysDown();

        u16* fb=(u16*)MODE3_FB;
        for(int i=0;i<240*160;i++) fb[i]=RGB5(0,0,0);

        numVisibleCats=0;
        for(int i=0;i<numCats;i++) flattenTree(&catList[i]);

        if(searching){
            for(int i=0;i<MAX_SEARCH;i++)
                if(searchName[i]) drawChar(10+i*FONT_WIDTH,0,searchName[i],RGB5(31,31,31));
            // Enter key to search
            if(keys & KEY_A){
                Cat* found=searchCat(searchName);
                if(found) currentSelection=found;
                searching=false;
            }
            // Cancel search
            if(keys & KEY_B) searching=false;
        } else {
            // Navigation
            int selIndex=0;
            while(selIndex<numVisibleCats && visibleCats[selIndex]!=currentSelection) selIndex++;

            if(keys & KEY_UP){ if(selIndex>0) currentSelection=visibleCats[selIndex-1]; if(scrollY>0) scrollY-=FONT_HEIGHT+2; }
            if(keys & KEY_DOWN){ if(selIndex<numVisibleCats-1) currentSelection=visibleCats[selIndex+1]; scrollY+=FONT_HEIGHT+2; }
            if(keys & KEY_LEFT){ currentSelection->expanded=false; }
            if(keys & KEY_RIGHT){ currentSelection->expanded=true; }
            if(keys & KEY_R){ searching=true; searchLength=0; memset(searchName,0,sizeof(searchName)); }
        }

        int y=10;
        for(int i=0;i<numCats;i++) y=drawTree(&catList[i],10,y,0);
    }
}
