// thunderclan_gba_cursor.cpp
#include <gba.h>
#include <string.h>
#include <stdio.h>

#define MAX_CATS 50
#define MAX_MATES 4
#define MAX_KITS 4
#define FONT_WIDTH 8
#define FONT_HEIGHT 8
#define KEYBOARD_ROWS 4
#define KEYBOARD_COLS 8
#define SCREEN_HEIGHT 160

struct Cat {
    char name[16];
    int numMates;
    Cat* mates[MAX_MATES];
    bool expandedMate[MAX_MATES];
    int numKits;
    Cat* kits[MAX_KITS];
    bool expanded;
    void addMate(Cat* mate) {
        if(numMates < MAX_MATES) {
            mates[numMates] = mate;
            expandedMate[numMates] = true;
            numMates++;
            if(mate->numMates < MAX_MATES) {
                mate->mates[mate->numMates] = this;
                mate->expandedMate[mate->numMates] = true;
                mate->numMates++;
            }
        }
    }
    void addKit(Cat* kit) {
        if(numKits < MAX_KITS) kits[numKits++] = kit;
    }
};

Cat catList[MAX_CATS];
int numCats = 0;
int scrollY = 0;
bool enteringName=false;
char newCatName[16];
int nameLength=0,kbRow=0,kbCol=0;
const char keyboard[KEYBOARD_ROWS][KEYBOARD_COLS]={
    {'A','B','C','D','E','F','G','H'},
    {'I','J','K','L','M','N','O','P'},
    {'Q','R','S','T','U','V','W','X'},
    {'Y','Z',' ','<','<','<','<','<'}
};
enum EntryMode{NONE,ADD_KIT,ADD_MATE};
EntryMode entryMode=NONE;
Cat* currentSelection=nullptr;
Cat* visibleCats[MAX_CATS];
int numVisibleCats=0;
bool searching=false;
char searchName[16];
int searchLength=0;
const unsigned char font[128*8]={0}; // placeholder font

volatile u16* sram=(volatile u16*)SRAM;

// Tiny 8x8 icons
const unsigned char iconMate[8]={
    0b00111100,0b01111110,0b11111111,0b11111111,
    0b11111111,0b01111110,0b00111100,0b00011000
};
const unsigned char iconKit[8]={
    0b00011000,0b00111100,0b01111110,0b01111110,
    0b01111110,0b00111100,0b00011000,0b00011000
};

// Draw a single character
void drawChar(int x,int y,char c,u16 color){
    const unsigned char* bitmap=font+(c*8);
    for(int dy=0;dy<8;dy++){
        unsigned char row=bitmap[dy];
        for(int dx=0;dx<8;dx++){
            if(row & (1<<(7-dx))){
                int px=x+dx, py=y+dy;
                if(px>=0 && px<240 && py>=0 && py<160) MODE3_FB[py][px]=color;
            }
        }
    }
}

// Draw a string
void drawText(int x,int y,const char* str,u16 color){
    while(*str){ drawChar(x,y,*str++,color); x+=FONT_WIDTH; }
}

// Flatten tree for navigation
void flattenTree(Cat* cat){
    visibleCats[numVisibleCats++]=cat;
    if(cat->expanded){
        for(int i=0;i<cat->numKits;i++) flattenTree(cat->kits[i]);
    }
}

// Draw tree with highlight bar and arrow
int drawTree(Cat* cat,int x,int y,int level=0){
    char buffer[64];
    char symbol = cat->expanded ? '-' : '+';
    sprintf(buffer,"%c %s",symbol,cat->name);

    u16 color=RGB5(31,31,31);
    if(cat==currentSelection) color=RGB5(31,31,0); // Highlight bar

    // Draw background highlight for selection
    if(cat==currentSelection){
        for(int i=0;i<FONT_HEIGHT;i++){
            for(int j=0;j<strlen(buffer)*FONT_WIDTH;j++){
                int px=x+j,py=y+i;
                if(px>=0 && px<240 && py>=0 && py<160) MODE3_FB[py][px]=RGB5(8,8,8);
            }
        }
    }

    drawText(x+8+level*10,y,buffer,color);

    // Draw arrow for selection
    if(cat==currentSelection){
        for(int i=0;i<8;i++){
            int px=x+i;
            int py=y+FONT_HEIGHT/2-4+i;
            if(px>=0 && px<240 && py>=0 && py<160) MODE3_FB[py][px]=RGB5(31,0,0);
        }
    }

    // Draw mate icon
    if(cat->numMates>0){
        for(int i=0;i<8;i++){
            unsigned char row=iconMate[i];
            for(int j=0;j<8;j++){
                if(row&(1<<(7-j))) MODE3_FB[y+i][x+level*10+strlen(cat->name)*FONT_WIDTH+j]=RGB5(0,0,31);
            }
        }
    }

    // Draw kit icons below parent
    for(int k=0;k<cat->numKits;k++){
        for(int i=0;i<8;i++){
            unsigned char row=iconKit[i];
            for(int j=0;j<8;j++){
                if(row&(1<<(7-j))) MODE3_FB[y+FONT_HEIGHT+i][x+(level+1)*10+j]=RGB5(31,31,0);
            }
        }
    }

    int startY=y+FONT_HEIGHT+8;
    if(cat->expanded){
        for(int i=0;i<cat->numKits;i++) startY=drawTree(cat->kits[i],x,startY,level+1);
    }
    return startY;
}

// On-screen keyboard
void drawKeyboard(){
    int startX=10,startY=120;
    for(int r=0;r<KEYBOARD_ROWS;r++){
        for(int c=0;c<KEYBOARD_COLS;c++){
            u16 color=(r==kbRow && c==kbCol)?RGB5(31,0,0):RGB5(31,31,31);
            char buf[2]; buf[0]=keyboard[r][c]; buf[1]=0;
            drawText(startX+c*FONT_WIDTH,startY+r*FONT_HEIGHT,buf,color);
        }
    }
    drawText(10,100,newCatName,RGB5(31,31,0));
}

void initCats(){
    Cat* firestar=&catList[numCats++];
    strcpy(firestar->name,"Firestar"); firestar->numMates=0; firestar->numKits=0; firestar->expanded=false;
    Cat* sandstorm=&catList[numCats++];
    strcpy(sandstorm->name,"Sandstorm"); sandstorm->numMates=0; sandstorm->numKits=0; sandstorm->expanded=false;
    firestar->addMate(sandstorm);
    currentSelection=firestar;
}

void saveTree(){for(int i=0;i<numCats;i++) memcpy((void*)(sram+i*sizeof(Cat)),&catList[i],sizeof(Cat));}
void loadTree(){for(int i=0;i<numCats;i++) memcpy(&catList[i],(void*)(sram+i*sizeof(Cat)),sizeof(Cat));}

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

        for(int y=0;y<160;y++) for(int x=0;x<240;x++) MODE3_FB[y][x]=RGB5(0,0,0);

        numVisibleCats=0;
        for(int i=0;i<numCats;i++) flattenTree(&catList[i]);

        // Navigation
        if(!enteringName && !searching){
            if(keys & KEY_UP){ int idx=0; while(idx<numVisibleCats && visibleCats[idx]!=currentSelection) idx++; if(idx>0) currentSelection=visibleCats[idx-1]; }
            if(keys & KEY_DOWN){ int idx=0; while(idx<numVisibleCats && visibleCats[idx]!=currentSelection) idx++; if(idx<numVisibleCats-1) currentSelection=visibleCats[idx+1]; }
            if(keys & KEY_A) currentSelection->expanded=!currentSelection->expanded;

            // Auto scroll
            int selIndex=0; while(selIndex<numVisibleCats && visibleCats[selIndex]!=currentSelection) selIndex++;
            int selY=selIndex*FONT_HEIGHT-scrollY;
            if(selY<0) scrollY-=FONT_HEIGHT;
            if(selY>SCREEN_HEIGHT-FONT_HEIGHT) scrollY+=FONT_HEIGHT;

            int y=10-scrollY;
            for(int i=0;i<numCats;i++) y=drawTree(&catList[i],10,y,0);

            if(keys & KEY_L) scrollY-=10;
            if(keys & KEY_R) scrollY+=10;
            if(keys & KEY_START) saveTree();
            if(keys & KEY_SELECT) loadTree();
            if(keys & KEY_B){ enteringName=true; nameLength=0; memset(newCatName,0,sizeof(newCatName)); kbRow=kbCol=0; entryMode=NONE; }
            if(keys & KEY_R){ searching=true; searchLength=0; memset(searchName,0,sizeof(searchName)); }
        }
        else if(enteringName){
            drawText(10,100,"ENTER NAME WITH ARROWS & A. START=CONFIRM",RGB5(31,31,0));
            if(keys & KEY_UP){ kbRow--; if(kbRow<0) kbRow=KEYBOARD_ROWS-1;}
            if(keys & KEY_DOWN){ kbRow++; if(kbRow>=KEYBOARD_ROWS) kbRow=0;}
            if(keys & KEY_LEFT){ kbCol--; if(kbCol<0) kbCol=KEYBOARD_COLS-1;}
            if(keys & KEY_RIGHT){ kbCol++; if(kbCol>=KEYBOARD_COLS) kbCol=0;}
            if(keys & KEY_A){ char c=keyboard[kbRow][kbCol]; if(c=='<'){if(nameLength>0)newCatName[--nameLength]=0;} else if(nameLength<15)newCatName[nameLength++]=c;}
            drawKeyboard();
            if(keys & KEY_START && nameLength>0){
                Cat* newCat=&catList[numCats++];
                strcpy(newCat->name,newCatName); newCat->numKits=0; newCat->numMates=0; newCat->expanded=false;
                if(entryMode==ADD_KIT) currentSelection->addKit(newCat);
                else if(entryMode==ADD_MATE) currentSelection->addMate(newCat);
                enteringName=false; entryMode=NONE;
            }
        }
    }
}
