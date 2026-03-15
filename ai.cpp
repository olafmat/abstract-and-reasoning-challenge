//%%writefile main.cpp

/**
 * @author: Olaf Matyja
 * This was my final submission for the 2020 Abstraction and Reasoning Challenge competition (ARC).
 * https://www.kaggle.com/competitions/abstraction-and-reasoning-challenge
 *
 * It scored 25th out of 913 competitors (top 3%), earning a silver medal.
 * The goal of the competition was to create an artificial intelligence capable of solving riddles similar to those on human IQ tests that it had never seen before.
 *
 * Note: The code had to be contained in a single file because that was the only way I could get Kaggle to run it.
 * The code doesn't use the heap and performs many other optimizations to achieve the best possible speed..
*/

#include <vector>
#include <set>
#include <string>
#include <iostream>
#include <cstring>
#include <ctime>
#include <fstream>
#include <streambuf>
#include <exception>
#include <map>
#include <algorithm>
#include <stdio.h>
#include <execinfo.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
#include "dirent.h"

using namespace std;

typedef int8_t col_t;
typedef int8_t num_t;
#pragma pack(1)

#define COLORS ((col_t)10)
#define MOST_POPULAR_COLOR ((col_t)10)
#define SECOND_POPULAR_COLOR ((col_t)11)
#define THIRD_POPULAR_COLOR ((col_t)12)
#define LAST_POPULAR_COLOR THIRD_POPULAR_COLOR
#define BORDER ((col_t)14)
#define EMPTY_CELL ((col_t)15)

#define MAX_SIZE 64 /*30*/
#define MIN_PAIRS 1
#define MAX_PAIRS 10
#define MAX_LIST_LENGTH 4096
//#define SMALL_ONLY
#define USE_AUTOMATA
//#define SKIP_IDLE_PASS
//#define DEBUG
//#define RECIPE_STATS
//#define HASH_CACHE
//#define SELECTED_ONLY
#define DEB cout << __LINE__ << endl

struct MemState {
    uint64_t cur;
    #ifdef DEBUG
        uint32_t objects;
        uint32_t blocks;
    #endif
};

class MemPool {
    uint8_t* pool;
    size_t allocated;
    MemState state;

public:
    MemPool(const size_t size) {
        pool = new uint8_t[size];
        #ifdef DEBUG
            memset(pool, 0xCD, size);
        #endif
        allocated = size;
        this->clear();
    }

    void* allocate(const size_t size) {
        uint8_t* res = pool + state.cur;
        state.cur += size;
        if (state.cur <= allocated) {
            #ifdef DEBUG
                for (int n = 0; n < size; n++) {
                    if (res[n] != 0xCD) {
                        cout << "ERROR memory overwritten" << endl;
                        throw "Memory overwritten";
                    }
                }
            #endif
            return res;
        }
        cout << "ERROR out of memory" << endl;
        print();
        throw "Out of memory";
    }

    template<typename T> T* allocate(const size_t size) {
        try {
            #ifdef DEBUG
                if (size) {
                    state.blocks++;
                }
                /*if (state.blocks % 100000 == 0) {
                    print();
                }*/
            #endif
            return (T*) allocate(size * sizeof(T));
        } catch(char *t) {
            cout << typeid(T).name() << endl;
            throw t;
        }
    }

    template<typename T> T* allocate() {
        try {
            #ifdef DEBUG
                state.objects++;
            #endif
            T* obj = (T*) allocate(sizeof(T));
            new (obj) T();
            return obj;
        } catch(char *t) {
            cout << typeid(T).name() << endl;
            throw t;
        }
    }

    void clear() {
        #ifdef DEBUG
            memset(pool, 0xCD, state.cur);
        #endif
        state.cur = 0;
        #ifdef DEBUG
            state.objects = 0;
            state.blocks = 0;
        #endif
    }

    MemState save() const {
        return state;
    }

    void restore(const MemState point) {
        #ifdef DEBUG
            if (state.cur > point.cur) {
                memset(pool + point.cur, 0xCD, state.cur - point.cur);
            }
        #endif
        state = point;
    }

    size_t getFreeMem() const {
        return allocated - state.cur;
    }

    #ifdef DEBUG
        uint32_t getObjectsNum() const {
            return state.objects;
        }
    #endif

    void print() const {
        // cout << "All memory " << allocated << endl;
        cout << "Used memory " << state.cur << " (" << (100.0 * state.cur / allocated) << " %)" << endl;
        #ifdef DEBUG
            cout << "Number of objects " << state.objects << endl;
            cout << "Bytes per object " << (((double)state.cur) / state.objects) << endl;
            cout << "Number of blocks " << state.blocks << endl;
            cout << "Bytes per block " << (((double)state.cur) / state.blocks) << endl;
        #endif
    }

    ~MemPool() {
        delete pool;
        allocated = 0;
    }
};

MemPool memory(15L << 30);

class HashSet;

class Item {
public:
    virtual bool matches(const Item *obj) const=0;

    virtual bool isGoal()=0;

    virtual bool foundCandidate(Item *obj)=0;

    virtual char getResultType() const=0;
};

class Hasheable: public Item {

public:
    #ifdef HASH_CACHE
    long hashCache;

    Hasheable(): hashCache(0L) {
    }
    #endif

    virtual long hash() const=0;
};

class HashSet {
    int bits;
    int mask;
    int length;
    int limit;
    Item ** table;
    uint64_t count;

public:
    HashSet(const int bits = 26) {
        this-> bits = bits;
        length = 1 << bits;
        limit = length * 4 / 5;
        mask = length - 1;
        table = memory.allocate<Item*>(length);
        memset(table, 0, length * sizeof(Item*));
        count = 0;
    }

    template<class T2> T2* addIfAbsent(T2 *item) {
        #ifdef HASH_CACHE
        long hash = item->hashCache;
        if (hash == 0L) {
            item->hashCache = hash = item->hash();
        }
        #else
        long hash = item->hash();
        #endif

        int ptr = ((hash << 2) ^ (hash >> (this->bits - 2))) & mask;
        int finalPtr = (ptr + 1000) % length;
        //cout << "adding " << typeid(*item).name() << " " << hash << " " << ptr << endl;
        bool rolled = false;
        while (true) {
            if (!table[ptr]) {
                table[ptr] = item;
                count++;
                if (count > limit) {
                    memory.print();
                    throw "hashset overflow 1";
                }
                //cout << "added  " << typeid(*item).name() << " " << hash << " " << ptr << endl;
                //item->print(0);
                //item->print(1);
                return item;
            }
            if (table[ptr]->isGoal()) {
               table[ptr]->foundCandidate(item);
            } else if (table[ptr]->matches(item)) {
                //cout << "delete " << typeid(*item).name() << " " << hash << " " << ptr << endl;
                return (T2*)table[ptr];
            }
            ptr++;
            if (ptr == finalPtr) {
                cout << "ERROR: too long series in hashtable " << typeid(*item).name() << endl;
                memory.print();
                throw "too long series in hashtable";
            }
            if (ptr >= length) {
                if (rolled) {
                    memory.print();
                    throw "hashset overflow 2";
                }
                rolled = true;
                ptr = 0;
            }
        }
    }

    template<class T2> T2* addGoal(T2 *item) {
        #ifdef HASH_CACHE
        long hash = item->hashCache;
        if (hash == 0L) {
            item->hashCache = hash = item->hash();
        }
        #else
        long hash = item->hash();
        #endif
        return addGoalAt(item, hash);
    }

    template<class T2> T2* addGoalAt(T2 *item, long hash) {
        int ptr = ((hash << 2) ^ (hash >> (this->bits - 2))) & mask;
        bool rolled = false;
        while (true) {
            if (!table[ptr]) {
                table[ptr] = item;
                count++;
                if (count > limit) {
                    memory.print();
                    throw "hashset overflow 3";
                }
                return item;
            }
            if (!table[ptr]->isGoal() && item->matches(table[ptr])) {
            //if (!table[ptr]->isGoal()) {
                //cout << typeid(*table[ptr]).name() << endl;
                item->foundCandidate(table[ptr]);
            }
            ptr++;
            if (ptr >= length) {
                if (rolled) {
                    memory.print();
                    throw "hashset overflow 4";
                }
                rolled = true;
                ptr = 0;
            }
        }
    }

    uint64_t getCount() {
        return count;
    }
};


struct Value {
};

struct Bool: public Value {
    bool v;

    void print(bool oneLine = false) const {
        cout << "Bool " << v << endl;
    }

    long hash() const {
        return 19825235956L + v;
    }

    bool verify() const {
        return true;
    }

    inline operator bool() const {
        return v;
    }

    inline bool operator == (const Bool &obj) const {
        return obj.v == v;
    }

    static const char type = 'B';
};

struct Num: public Value {
    num_t v;

    void print(bool oneLine = false) const {
        cout << "Num " << (int)v << endl;
    }

    long hash() const {
        return 643346735582L + v;
    }

    bool verify() const {
        return true;
    }

    inline operator num_t() const {
        return v;
    }

    inline bool operator == (const Num &obj) const {
        return obj.v == v;
    }

    static const char type = 'N';
};

struct Col: public Value {
    col_t v;

    void print(bool oneLine = false) const {
        cout << "Col " << (int)v << endl;
    }

    long hash() const {
        return 1042401248902L + v;
    }

    bool verify() const {
        return v >= -1 && v < COLORS;
    }

    inline operator col_t() const {
        return v;
    }

    inline bool operator == (const Col &obj) const {
        return obj.v == v;
    }


    static const char type = 'C';
};

struct Pos: public Value {
    num_t x, y;

    void print(bool oneLine = false) const {
        cout << "Pos " << (int)x << "," << (int)y << endl;
    }

    bool verify() const {
        return true;
    }

    long hash() const {
        return 74392559835632L + (x << 8) + y;
    }

    inline bool operator == (const Pos &obj) const {
        return obj.x == x && obj.y == y;
    }


    static const char type = 'P';
};

struct Rect: public Value {
    num_t x1, y1, x2, y2;

    num_t width() const {
        return x2 - x1;
    }

    num_t height() const {
        return y2 - y1;
    }

    bool verify() const {
        return x2 >= x1 - 1 && y2 >= y1 - 1;
    }

    void print(bool oneLine = false) const {
        cout << "Rect " << (int)x1 << "," << (int)y1 << " " << (int)x2 << "," << (int)y2 << endl;
    }

    long hash() const {
        return 6965941471509732L + x1 + (y1 << 8) + (x2 << 16) + (y2 << 24);
    }

    bool isEmpty() const {
        return x2 <= x1 || y2 <= y1;
    }

    bool operator == (const Rect &r) const {
        return x1 == r.x1 && y1 == r.y1 && x2 == r.x2 && y2 == r.y2;
    }

    int area() const {
        return (y2 - y1) * (x2 - x1);
    }

    static const Rect empty() {
        Rect rect;
        rect.x1 = 0;
        rect.y1 = 0;
        rect.x2 = 0;
        rect.y2 = 0;
        return rect;
    }

    static const char type = 'R';
};

Rect intersection(const Rect a, const Rect b) {
    Rect r;
    r.x1 = max(a.x1, b.x1);
    r.y1 = max(a.y1, b.y1);
    r.x2 = min(a.x2, b.x2);
    r.y2 = min(a.y2, b.y2);
    if (r.x2 < r.x1) {
        r.x2 = r.x1;
    }
    if (r.y2 < r.y1) {
        r.y2 = r.y1;
    }
    return r;
}



template<typename R> inline R bitmask(int width) {
    return width < 64 ? (R)((((uint64_t) 1) << width) - 1) : ((R)0) - 1;
}

template<typename R> R* andMask(R* res, const R* a, const R* b, const int height) {
    R* bres = res;
    const R* ba = a;
    const R* bb = b;

    for (int i = 0; i < height; i++) {
        *bres = *ba & *bb;
        bres++;
        ba++;
        bb++;
    }

    return res;
};

template<typename R> R* andNotMask(R* res, const R* a, const R* b, const int heightA, const int heightB) {
    R* bres = res;
    const R* ba = a;
    const R* bb = b;
    const int minHeight = min(heightA, heightB);

    for (int i = 0; i < minHeight; i++) {
        *bres = *ba &~ *bb;
        bres++;
        ba++;
        bb++;
    }
    if (heightA > heightB) {
        memcpy(bres, ba, (heightA - heightB) * sizeof(R));
    }

    return res;
};

template<typename R> R* orMask(R* res, const R* a, const R* b, const int heightA, const int heightB) {
    R* bres = res;
    const R* ba = a;
    const R* bb = b;
    const int minHeight = min(heightA, heightB);

    for (int i = 0; i < minHeight; i++) {
        *bres = *ba | *bb;
        bres++;
        ba++;
        bb++;
    }
    if (heightA > heightB) {
        memcpy(bres, ba, (heightA - heightB) * sizeof(R));
    }
    if (heightB > heightA) {
        memcpy(bres, bb, (heightB - heightA) * sizeof(R));
    }

    return res;
};

template<typename R> R* xorMask(R* res, const R* a, const R* b, const int heightA, const int heightB) {
    R* bres = res;
    const R* ba = a;
    const R* bb = b;
    const int minHeight = min(heightA, heightB);

    for (int i = 0; i < minHeight; i++) {
        *bres = *ba ^ *bb;
        bres++;
        ba++;
        bb++;
    }
    if (heightA > heightB) {
        memcpy(bres, ba, (heightA - heightB) * sizeof(R));
    }
    if (heightB > heightA) {
        memcpy(bres, bb, (heightB - heightA) * sizeof(R));
    }

    return res;
};

template<typename R> R* notMask(R* res, const R* a, const int width, const int height) {
    const R mask = bitmask<R>(width);
    for (int i = 0; i < height; i ++) {
        res[i] = a[i] ^ mask;
    }
    return res;
};

template<typename R> void resetInPlace(R* res, const R* b, const int height) {
    if (!b) {
        return;
    }
    R* bres = res;
    const R* bb = b;

    for (int i = 0; i < height; i++) {
        *bres &=~ *bb;
        bres++;
        bb++;
    }
};

template<typename R> R* overlayMask(R* res, const R* a, const R* background, const R* img, const int height) {
    R* bres = res;
    const R* ba = a;
    const R* bbackground = background;
    const R* bimg = img;

    for (int i = 0; i < height; i++) {
        *bres = (*ba & *bbackground) | *bimg;
        bres++;
        ba++;
        bbackground++;
        bimg++;
    }

    return res;
};

template<typename R> void trimWidth(R* b, num_t width, int height) {
    const R mask = bitmask<R>(width);
    for (int y = 0; y < height; y++) {
        b[y] &= mask;
    }
}

template<typename R> R* cloneMask(const R* src, const int height) {
    if (!src) {
        return NULL;
    }
    R* res = memory.allocate<R>(height);
    memcpy(res, src, height * sizeof(R));
    return res;    
};

template<typename R> const R* zeroMask() {
    static const R zeros[MAX_SIZE] = {0};
    return zeros;
};

template<typename R> R* nullifyIfEmpty(R* map, const int height, const MemState memState) {
    static const R zeros[MAX_SIZE] = {0};
    if (memcmp(map, zeros, height * sizeof(R)) == 0) {
        memory.restore(memState);
        return NULL;
    }
    return map;
};

template<typename R> R inline rangeMask(int x1, int x2) {
    return (R)((x2 < 64 ? (((uint64_t) 1) << x2) : (uint64_t)0) - (((uint64_t) 1) << x1));
};

template<typename R> R* copyRect(const R* a, const R* b, const Rect where, const int height) {
    if (a == NULL) {
        if (b == NULL) {
            return NULL;
        }
        a = zeroMask<R>();
    }
    if (b == NULL) {
        b = zeroMask<R>();
    }

    R* res = memory.allocate<R>(height);
    if (where.isEmpty()) {
        memcpy(res, a, height * sizeof(R));
    } else {
        const R mask = rangeMask<R>(where.x1, where.x2);
        const R nmask = ~mask;

        if (where.y1 > 0) {
            memcpy(res, a, where.y1 * sizeof(R));
        }
        for (int y = where.y1; y < where.y2; y++) {
            res[y] = (a[y] & nmask) | (b[y] & mask);
        }
        if (where.y2 < height) {
            memcpy(res + where.y2, a + where.y2, (height - where.y2) * sizeof(R));
        }
    }
    return res;
};

template<typename R> void localFilter(R* res, const R* a, const int width, const int height, R (* kernel)(R prev, R cur, R next)) {
    const R mask = bitmask<R>(width);
    R prev = 0;
    R next = a[0];
    int height1 = height - 1;
    for (int i = 0; i < height; i++) {
        R cur = next;
        next = i < height1 ? a[i + 1] : (R)0;
        res[i] = kernel(prev, cur, next) & mask;
        prev = cur;
    }
};

template<typename R> void localFilter2(R* res, const R* a, const int width, const int height, R (* kernel)(R prev, R cur, R next)) {
    R prev = 0;
    R next = a[0];
    int height1 = height - 1;
    for (int i = 0; i < height; i++) {
        R cur = next;
        next = i < height1 ? a[i + 1] : (R)0;
        res[i] = kernel(prev, cur, next);
        prev = cur;
    }
};

template<typename R> int countWhite(const R* src, const int height) {
    if (!src) {
        return 0;
    }
    int count = 0;
    for (int i = 0; i < height; i++) {
        R row = src[i];
        while (row != (R)0) {
            row &= row - 1;
            count++;
        }
    }
    return count;
}

static struct HashEmpty {
    long hash[MAX_SIZE + 1];
    HashEmpty() {
        long res = 339385;
        for (int i = 0; i <= MAX_SIZE; i++) {
            hash[i] = res;
            res = res * 144451;
        }
    }
} hashEmpty;

template<typename R> void printBitmap(const R* bitmap, int width, int height) {
    if (!bitmap) {
        cout << "empty" << endl;
        return;
    }
    for (int y = 0; y < height; y++) {
        for (num_t x = 0; x < width; x++) {
            cout << (bitmap[y] & (1ll << x) ? 'X' : '.');
        }
        if (width < (sizeof(R) << 3) && (bitmap[y] >> width) != 0) {
            cout << endl << "ERROR too broad " << (int)width << ' ' << (uint64_t)bitmap[y] << ' ' << (int)y << endl;
            // throw "too broad";
        }
        cout << endl;
    }
    //cout << endl;
}


template<typename R> struct Bitmap: public Value {
    num_t width;
    num_t height;

    inline Rect getRect() const {
        Rect r;
        r.x1 = 0;
        r.x2 = width;
        r.y1 = 0;
        r.y2 = height;
        return r;
    }

    inline Rect getRect2() const {
        Rect r;
        r.x1 = 0;
        r.x2 = width;
        r.y1 = 0;
        r.y2 = height;
        return r;
    }

    long hashR(const R* bitmap) const {
        if (!bitmap) {
            return hashEmpty.hash[height];
        }
        long res = 339385;
        for (int i = 0; i < height; i++) {
            res = res * 144451 + bitmap[i];
        }
        return res;
    }

    void printBitmap(const R* bitmap) const {
        ::printBitmap<R>(bitmap, this->width, this->height);
    }

    bool verifyBitmap(const R* bitmap) const {
        if (!bitmap) {
            return true;
        }

        for (int y = 0; y < this->height; y++) {
            if (this->width < (sizeof(R) << 3) && (bitmap[y] >> this->width) != 0) {
                cout << "ver1 " << endl;
                printBitmap(bitmap);
                return false;
            }
        }

        return true;
    }
};

template<typename R> struct Mono: public Bitmap<R> {
    R* bitmap;
    col_t color;

    Mono(): bitmap(NULL) {
    }

    void setData3x3(R r0, R r1, R r2) {
        this->width = 3;
        this->height = 3;
        this->bitmap = memory.allocate<R>(3);
        this->bitmap[0] = r0;
        this->bitmap[1] = r1;
        this->bitmap[2] = r2;
        this->color = 0;
    }

    void prepareEmpty(num_t width, num_t height, col_t color) {
        this->bitmap = NULL;
        this->width = width;
        this->height = height;
        this->color = color;
    }

    R* prepare(num_t width, num_t height, col_t color) {
        this->bitmap = memory.allocate<R>(height);
        this->width = width;
        this->height = height;
        this->color = color;
        return bitmap;
    }

    void prepareEmpty(const Mono<R> &src) {
        this->bitmap = NULL;
        this->width = src.width;
        this->height = src.height;
        this->color = src.color;
    }

    R* prepare(const Mono<R> &src) {
        this->bitmap = memory.allocate<R>(src.height);
        this->width = src.width;
        this->height = src.height;
        this->color = src.color;
        return bitmap;
    }

    static const Mono<R> empty() {
        Mono<R> mono;
        mono.bitmap = NULL;
        mono.width = 0;
        mono.height = 0;
        mono.color = -1;
        return mono;
    }

    void localFilter(const Mono<R>& a, R (* kernel)(R prev, R cur, R next)) {
        if (!a.bitmap || !a.height) {
            this->prepareEmpty(a);
        } else {
            R* res = this->prepare(a);
            ::localFilter<R>(res, a.bitmap, a.width, a.height, kernel);
        }
    }

    void localFilter2(const Mono<R>& a, R (* kernel)(R prev, R cur, R next)) {
        if (!a.bitmap || !a.height) {
            this->prepareEmpty(a);
        } else {
            R* res = this->prepare(a);
            ::localFilter2<R>(res, a.bitmap, a.width, a.height, kernel);
        }
    }

    void print(bool oneLine = false) const {
        cout << "Mono " << (int)this->width << "x" << (int)this->height << " color " << (int)this->color << endl;
        if (!oneLine) {
            this->printBitmap(this->bitmap);
        }
    }

    bool verify() const {
        if (this->width < 0 || (((R)1) << (this->width - 1)) == 0 || this->height < 0) {
            cout << "ver2 " << endl;
            return false;
        }

        return this->verifyBitmap(this->bitmap);
    }

    long hash() const {
        return 74925956328L + (long(this->height) << 16) + (long(this->width) << 8) + this->hashR(bitmap) + 56385L * color;
    }

    bool operator == (const Mono<R> &obj) const {
        if (obj.width != this->width || obj.height != this->height || obj.color != this->color) {
            return false;
        }
        const R* bitmap1 = this->bitmap ? this->bitmap : zeroMask<R>();
        const R* bitmap2 = obj.bitmap ? obj.bitmap : zeroMask<R>();
        return !memcmp(bitmap1, bitmap2, int(this->height) * sizeof(R));
    }

    static const char type = 'M';
};

template<typename R> struct MonoRect: public Value {
    Mono<R> mono;
    Rect rect;

    inline operator Mono<R>&() {
        return mono;
    }

    inline operator Rect&() {
        return rect;
    }

    void print(bool oneLine = false) const {
        cout << "Mono";
        rect.print(oneLine);
        if (!oneLine) {
            mono.print();
        }
    }

    bool verify() const {
        return rect.verify() && mono.verify();
    }

    long hash() const {
        return 2358838753240943L + mono.hash() * 14851 + rect.hash();
    }

    bool operator == (const MonoRect<R> &obj) const {
        return (obj.mono == mono) && (obj.rect == rect);
    }


    static const char type = 'W';
};

static struct ColorTables {
    int count[1 << COLORS];
    col_t guess[1 << COLORS];
    col_t first[1 << COLORS];
    col_t last[1 << COLORS];

    ColorTables() {
        for (int colors = 0; colors < (1 << COLORS); colors++) {
            int num = 0;
            for (col_t c = 0; c < COLORS; c++) {
                if ((colors >> c) & 1) {
                    num++;
                }
            }
            count[colors] = num;

            col_t f = -1;
            for (col_t c = 0; c < COLORS; c++) {
                if ((colors >> c) & 1) {
                    f = c;
                    break;
                }
            }
            first[colors] = f;

            col_t l = -1;
            for (col_t c = COLORS - 1; c >= 1; c--) {
                if ((colors >> c) & 1) {
                    l = c;
                    break;
                }
            }
            last[colors] = l;

            col_t col = 0;
            for (col_t c = 1; c < COLORS; c++) {
                if ((colors >> c) & 1) {
                    if (col) {
                        col = -1;
                        break;
                    }
                    col = c;
                }
            }
            guess[colors] = col;
        }
    }
} colorTables;

inline col_t ensureCol(const col_t color) {
    return color >= 0 ? color : 0;
}

template<typename R> struct Image: public Bitmap<R> {
    uint16_t colors;
    R* bitmaps;

    #define forColors(img) \
        const R* bitmap = (img)->bitmaps; \
        const num_t imgHeight = (img)->height; \
        for (uint16_t cols = (img)->colors; \
             cols; \
             cols &= (cols - 1), \
             bitmap += imgHeight)
    #define currentColor colorTables.first[cols]

    #define isBitmap1 ((cols1 >> col) & (R)1)
    #define isBitmap2 ((cols2 >> col) & (R)1)
    #define forColors2(img1, img2) \
        const R* bitmap1 = (img1)->bitmaps; \
        const R* bitmap2 = (img2)->bitmaps; \
        const int height1 = (img1)->height; \
        const int height2 = (img2)->height; \
        const uint16_t cols1 = (img1)->colors; \
        const uint16_t cols2 = (img2)->colors; \
        uint16_t cols = cols1 | cols2; \
        col_t col = colorTables.first[cols]; \
        for (; \
            cols; \
            (isBitmap1 ? (bitmap1 += height1) : 0), \
            (isBitmap2 ? (bitmap2 += height2) : 0), \
            cols &= (cols - 1), \
            col = colorTables.first[cols] \
        )

    inline bool isColor(const col_t color) const {
        return color >= 0 && ((colors >> color) & 1);
    }

    const R* getBackground() const {
        return (colors & 1) ? bitmaps : zeroMask<R>();
    }

    col_t guessColor() const {
        return colorTables.guess[colors];
    }

    R* prepare(num_t width, num_t height) {
        this->width = width;
        this->height = height;
        bitmaps = memory.allocate<R>(0);
        colors = 0;
        return bitmaps;
    }

    R* prepare(const Bitmap<R> &src) {
        this->width = src.width;
        this->height = src.height;
        bitmaps = memory.allocate<R>(0);
        colors = 0;
        return bitmaps;
    }

    void createBackground() {
        const R mask = bitmask<R>(this->width);
        for (int y = 0; y < this->height; y++) {
            bitmaps[y] = mask;
        }
        R* bitmaps = this->bitmaps;
        const int height = this->height;
        const int size = colorTables.count[colors] * height;
        for (int offset = height; offset < size; offset += height) {
            resetInPlace<R>(bitmaps, bitmaps + offset, height);
        }
    }

    void getPopularColors(col_t *res, uint16_t constColors) const {
        int maxCount[3] = {0};
        res[0] = res[1] = res[2] = 0;
        forColors(this) {
            col_t current = currentColor;
            if ((constColors >> current) & 1) {
                continue;
            }
            int count = 0;
            for (int y = 0; y < imgHeight; y++) {
                R row = bitmap[y];
                while(row != (R)0) {
                    count++;
                    row &= row - 1;
                }
            }
            int i;
            for (i = 2; i >= 0; i--) {
                if (count > maxCount[i]) {
                    if (i < 2) {
                        res[i + 1] = res[i];
                        maxCount[i + 1] = maxCount[i];
                    }
                } else {
                    break;
                }
            }
            if (i < 2) {
                res[i + 1] = current;
                maxCount[i + 1] = count;
            }
        }
    }

    void decomposeColors(const R** bitmaps) const {
        memset(bitmaps, 0, sizeof(R*) * COLORS);
        forColors(this) {
            bitmaps[currentColor] = bitmap;
        }
    }

    col_t getColorAt(int x, int y) const {
        forColors(this) {
            if ((bitmap[y] >> x) & 1) {
                return currentColor;
            }
        }
        return -1;
    }

    void print(bool oneLine = false) const {
        cout << "Image " << (int)this->width << "x" << (int)this->height << endl;
        if (!oneLine) {
            for (num_t y = 0; y < this->height; y++) {
                for (num_t x = 0; x < this->width; x++) {
                    int found = 0;
                    forColors(this) {
                        if (bitmap[y] & (1 << x)) {
                            cout << (int) currentColor;
                            found++;
                        }
                    }
                    if (found != 1) {
                        printBitmaps();
                        cout << endl << "ERROR " << (int)x << "," << (int)y << " found=" << found << endl;
                        throw "Invalid image";
                    }
                }
                cout << endl;
            }
        }
    }

    bool verify() const {
        if (this->width < 0 || (((R)1) << (this->width - 1)) == 0 || this->height < 0) {
            cout << "ver3 " << endl;
            return false;
        }
        for (num_t y = 0; y < this->height; y++) {
            for (num_t x = 0; x < this->width; x++) {
                int found = 0;
                forColors(this) {
                    if ((bitmap[y] & (((R)1) << x)) != (R)0) {
                        found++;
                    }
                }
                if (found != 1) {
                    cout << "ver4 " << found << " " << (int)x << " " << (int)y << endl;
                    printBitmaps();
                    cout << "end" << endl;
                    return false;
                }
            }
        }
        forColors(this) {
            if (!this->verifyBitmap(bitmap)) {
                cout << "ver5 " << (int)currentColor << endl;
                return false;
            }
        }
        return true;
    }

    void printBitmaps() const {
        forColors(this) {
            cout << endl << "color " << (int)currentColor << endl;
            this->printBitmap(bitmap);
        }
    }

    long hash() const {
        long res = 5892659853985L + (((int)this->height) << 12) + (((int)this->width) << 6) + (((int)colors) << 4);
        R* bitmap = bitmaps;
        for(col_t col = 0; col < COLORS; col++) {
            if ((colors >> col) & 1) {
                res = res * 997 + this->hashR(bitmap);
                bitmap += this->height;
            } else{
                res = res * 997 + this->hashR(NULL);
            }
        }
        return res;
    }

    bool operator == (const Image<R>& img) const {
        if (this->width != img.width || this->height != img.height) {
            return false;
        }
        if (this->colors == img.colors) {
            return !memcmp(this->bitmaps, img.bitmaps, colorTables.count[this->colors] * int(this->height) * sizeof(R));
        }
        forColors2(this, &img) {
            if (memcmp(isBitmap1 ? bitmap1 : zeroMask<R>(), isBitmap2 ? bitmap2 : zeroMask<R>(), int(this->height) * sizeof(R))) {
                return false;
            }
        }
        return true;
    }

    static const Image<R> empty() {
        Image<R> img;
        img.bitmaps = memory.allocate<R>(0);
        img.width = 0;
        img.height = 0;
        img.colors = 0;
        return img;
    }

    static const char type = 'I';
};


inline Rect getRect(Rect r) {
    return r;
}

template <typename R> inline Rect getRect(Bitmap<R>* r) {
    return r->getRect();
}

template <class T> struct ListItem {
    ListItem<T> * next;
    T val;
};

template <class T> struct List: public Value {
    uint16_t size;
    ListItem<T> *list;

    bool verify() const {
        if (size < 0 || size > MAX_LIST_LENGTH) {
            return false;
        }
        uint16_t size1 = 0;
        const ListItem<T> * item = list;
        while (item != NULL && size1 <= size) {
            if (!item->val.verify()) {
                return false;
            }
            item = item->next;
            size1++;
        }
        return size == size1;
    }

    void prepare() {
        list = NULL;
        size = 0;
    }

    T* newItem() {
        ListItem<T> *item = memory.allocate<ListItem<T> >();
        size++;
        item->next = list;
        list = item;
        return &item->val;
    }

    void print(bool oneLine = false) const {
        cout << "list " << size << endl;
        if (!oneLine) {
            const ListItem<T> * item = list;
            for(int i = 0; item && i < MAX_LIST_LENGTH; i++) {
                item->val.print();
                item = item->next;
            }
            cout << "<end>" << endl;
        }
    }

    long hash() const {
        long hash = 365456265782687166L + size;
        const ListItem<T> * item = list;
        for(int i = 0; item && i < MAX_LIST_LENGTH; i++) {
            hash = hash * 997 + item->val.hash();
            item = item->next;
        }
        return hash;
    }

    bool contains(const T& obj) const {
        const ListItem<T> * item = list;
        for(int i = 0; item && i < MAX_LIST_LENGTH; i++) {
            if (obj == item->val) {
                return true;
            }
            item = item->next;
        }
        return false;
    }

    bool operator == (const List<T> &r) const {
        if (size != r.size) {
            return false;
        }
        const ListItem<T> * item1 = list;
        const ListItem<T> * item2 = r.list;
        for(int i = 0; item1 && item2 && i < MAX_LIST_LENGTH; i++) {
            if (!(item1->val == item2->val)) {
                return false;
            }
            item1 = item1->next;
            item2 = item2->next;
        }
        return item1 == NULL && item2 == NULL;
    }
};

struct RectList: public List<Rect> {
    static const char type = 'r';
};

template<typename R> struct MonoList: public List<MonoRect<R> > {
    static const char type = 'm';
};




#if defined(RECIPE_STATS) || defined(DEBUG)
    struct Counter {
        int all;
        int added;

        Counter(): all(0), added(0) {
        }
    };
#endif

#ifdef RECIPE_STATS
    std::map<std::string, Counter> recipeStats;
#endif


template<int PAIRS, typename R> struct TestData;

class Transform: public Hasheable {
public:
    virtual bool isReasonable() const {
        return true;
    }

    virtual void recalc(const int pair)=0;

    virtual void recalcWithAncestors(int pair, std::set<Transform*> &calculated)=0;

    void recalcWithAncestors(int pair) {
        std::set<Transform*> calculated;
        recalcWithAncestors(pair, calculated);
    }

    virtual void print(int pair) const=0;

    virtual void printRecipe(std::string indent = "")=0;

    virtual bool foundCandidate(Item *obj) {
        return false;
    }

    virtual bool isGoal() {
        return false;
    }

    virtual ~Transform() {};
};

template <int PAIRS, class V1, class V2> bool isSameSize(const V1* imgs, const V2* target) {
    for (int pair = 0; pair < PAIRS; pair++) {
        const V1 *c1 = imgs + pair;
        const V2 *c2 = target + pair;
        if (c1 -> width != c2 -> width || c1 -> height != c2 -> height) {
            return false;
        }
    }
    return true;
}

template <int PAIRS, class V> class TransformTempl: public Transform {
public:
    TransformTempl<PAIRS, V>* next;
    V r[PAIRS];

    virtual bool couldBeSolution(const TransformTempl<PAIRS, V>* target) const {
        return false;
    }

    virtual void setAllData(const V* r) {
        cout << "ERROR: setAllData called not for Source" << endl;
        throw "ERROR: setAllData called not for Source";
    }

    void recalcAll() {
        for (int w = 0; w < PAIRS; w++) {
            this->recalc(w);
        }
    }

    bool verify() {
        for (int pair = 0; pair < PAIRS; pair++) {
            if (!this->r[pair].verify()) {
                return false;
            }
        };
        return true;
    }

    virtual long hash() const {
        long h = 0;
        for (int w = 0; w < PAIRS; w++) {
            h += (h * 7321) ^ r[w].hash();
        }
        return h;
    }

    virtual void print(int pair) const {
        r[pair].print();
    }

    virtual void printRecipe(std::string indent = "") {
        const char* name = typeid(*this).name();
        cout << indent << name << endl;
        #ifdef DEBUG
            if (!this->r[0].verify()) {
                cout << "ERROR invalid data " << typeid(*this).name() << endl;
            }
        #endif
        #ifdef RECIPE_STATS
            recipeStats[name].added++;
        #endif
    };

    virtual bool matches(const Item *obj) const {
        if (obj->getResultType() != V::type) {
            return false;
        }
        const TransformTempl<PAIRS, V>* obj2 = (const TransformTempl<PAIRS, V>*)obj;
        /*const TransformTempl<PAIRS, V>* obj2 = dynamic_cast<const TransformTempl<PAIRS, V>*>(obj);
        if (!obj2) {
            return false;
        }*/
        for (int w = 0; w < PAIRS; w++) {
            if (!(r[w] == obj2->r[w])) {
                return false;
            }
        }
        return true;
    }

    virtual char getResultType() const {
        return V::type;
    }

    virtual ~TransformTempl() {};
};

template<int PAIRS, class V> class Source: public TransformTempl<PAIRS, V> {
public:
    Source() {
    }

    void setData(int pair, const V* r) {
        this->r[pair] = *r;
    }

    virtual void setAllData(const V* r) {
        for (int pair = 0; pair < PAIRS; pair++) {
            setData(pair, r);
        }
    }

    virtual void recalc(const int pair) {
    }

    virtual void recalcWithAncestors(int pair, std::set<Transform*> &calculated) {
        calculated.insert(this);
    }

    virtual void printRecipe(std::string indent = "") {
        TransformTempl<PAIRS, V>::printRecipe(indent);
        for (int pair = 0; pair < PAIRS; pair++) {
            cout << indent << "    ";
            this->r[pair].print(true);
        }
    }

    virtual ~Source() {};
};

template<int PAIRS, class V, class S1> class Transform1: public TransformTempl<PAIRS, V> {
public:
    TransformTempl<PAIRS, S1> *s1;

    void setData(TransformTempl<PAIRS, S1>* source) {
        this->s1 = source;
    }

    virtual void recalcWithAncestors(int pair, std::set<Transform*> &calculated) {
        if (!calculated.count(this)) {
            calculated.insert(this);
            s1->recalcWithAncestors(pair, calculated);
            this->recalc(pair);
        }
    }

    virtual void printRecipe(std::string indent = "") {
        TransformTempl<PAIRS, V>::printRecipe(indent);
        #ifdef DEBUG
        if (!this->r[0].verify()) {
            cout << "s1 " << typeid(*this->s1).name() << endl;
            this->s1->print(0);
            cout << "ends" << endl;
        }
        #endif
        this->s1->printRecipe(indent + "    ");
    }

    virtual ~Transform1() {};
};

template<int PAIRS, class V, class S1, class S2> class Transform2: public TransformTempl<PAIRS, V> {
public:
    TransformTempl<PAIRS, S1> *s1;
    TransformTempl<PAIRS, S2> *s2;

    void setData(TransformTempl<PAIRS, S1>* s1, TransformTempl<PAIRS, S2>* s2) {
        this->s1 = s1;
        this->s2 = s2;
    }

    virtual void recalcWithAncestors(int pair, std::set<Transform*> &calculated) {
        if (!calculated.count(this)) {
            calculated.insert(this);
            s1->recalcWithAncestors(pair, calculated);
            s2->recalcWithAncestors(pair, calculated);
            this->recalc(pair);

            /*cout << "recalc " << typeid(*this).name() << endl;
            s1->print(pair);
            s2->print(pair);
            this->print(pair);
            cout << "end" << endl;*/
        }
    }

    virtual void printRecipe(std::string indent = "") {
        TransformTempl<PAIRS, V>::printRecipe(indent);
        #ifdef DEBUG
        if (!this->r[0].verify()) {
            cout << "s1 " << typeid(*this->s1).name() << endl;
            this->s1->print(0);
            cout << "s2 " << typeid(*this->s2).name() << endl;
            this->s2->print(0);
            cout << "ends" << endl;
        }
        #endif
        this->s1->printRecipe(indent + "    ");
        this->s2->printRecipe(indent + "    ");
    }

    virtual ~Transform2() {};
};

template<int PAIRS, class V, class S1, class S2, class S3> class Transform3: public TransformTempl<PAIRS, V> {
public:
    TransformTempl<PAIRS, S1> *s1;
    TransformTempl<PAIRS, S2> *s2;
    TransformTempl<PAIRS, S3> *s3;

    void setData(TransformTempl<PAIRS, S1>* s1, TransformTempl<PAIRS, S2>* s2, TransformTempl<PAIRS, S3>* s3) {
        this->s1 = s1;
        this->s2 = s2;
        this->s3 = s3;
    }

    virtual void recalcWithAncestors(int pair, std::set<Transform*> &calculated) {
        if (!calculated.count(this)) {
            calculated.insert(this);
            s1->recalcWithAncestors(pair, calculated);
            s2->recalcWithAncestors(pair, calculated);
            s3->recalcWithAncestors(pair, calculated);
            this->recalc(pair);
        }
    }

    virtual void printRecipe(std::string indent = "") {
        TransformTempl<PAIRS, V>::printRecipe(indent);
        #ifdef DEBUG
        if (!this->r[0].verify()) {
            cout << "s1 " << typeid(*this->s1).name() << endl;
            this->s1->print(0);
            cout << "s2 " << typeid(*this->s2).name() << endl;
            this->s2->print(0);
            cout << "s3 " << typeid(*this->s3).name() << endl;
            this->s3->print(0);
            cout << "ends" << endl;
        }
        #endif
        this->s1->printRecipe(indent + "    ");
        this->s2->printRecipe(indent + "    ");
        this->s3->printRecipe(indent + "    ");
    }

    virtual ~Transform3() {};
};

template<int PAIRS, typename R> class OverlayImage: public Transform2<PAIRS, Image<R>, Image<R>, Image<R> > {
public:
    virtual bool couldBeSolution(const TransformTempl<PAIRS, Image<R> >* target) const {
        return isSameSize<PAIRS, Image<R>, Image<R> >(this->s1->r, target->r);
    }

    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<PAIRS, Image<R>, Image<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int pair) {
        const Image<R> &c1 = this->s1->r[pair];
        const Image<R> &c2 = this->s2->r[pair];
        const num_t width = c1.width;
        const num_t width2 = c2.width;
        const num_t height = c1.height;
        const num_t minHeight = min(height, c2.height);
        Image<R> &res = this->r[pair];
        res.prepare(c1);
        memory.allocate<R>(height);
        const R* background = c2.getBackground();
        uint16_t colors = 1;
        forColors2(&c1, &c2) {
            if (!col) {
                continue;
            }
            R* b;
            if (!isBitmap1) {
                if (!isBitmap2) {
                    b = NULL;
                } else {
                    b = memory.allocate<R>(height);
                    memcpy(b, bitmap2, minHeight * sizeof(R));
                    if (width < width2) {
                        trimWidth<R>(b, width, minHeight);
                    }
                    if (minHeight < height) {
                        memset(b + minHeight, 0, (height - minHeight) * sizeof(R));
                    }
                }
            } else {
                MemState memState = memory.save();
                b = memory.allocate<R>(height);
                if (!isBitmap2) {
                    andMask<R>(b, bitmap1, background, minHeight);
                } else {
                    overlayMask<R>(b, bitmap1, background, bitmap2, minHeight);
                }
                if (minHeight < height) {
                    memcpy(b + minHeight, bitmap1 + minHeight, (height - minHeight) * sizeof(R));
                }
                if (width < width2) {
                    trimWidth<R>(b, width, height);
                }
                b = nullifyIfEmpty<R>(b, height, memState);
            }
            if (b != NULL) {
                colors |= (((uint16_t)1) << col);
            }
        }
        res.colors = colors;
        res.createBackground();
    }

    static OverlayImage<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        OverlayImage<PAIRS, R> *obj = memory.allocate<OverlayImage<PAIRS, R> >();
        obj->setData(data.img1, data.img2);
        return obj;
    }

    virtual ~OverlayImage() {};
};

template<typename R> void overlayMono(Image<R> &res, const Image<R> &c1, const Mono<R> &c2, col_t col) {
    if (col < 0) {
        col = 0;
    }
    const num_t width = c1.width;
    const int c1Height = c1.height;
    const int height = min(c1Height, (int)c2.height);
    res.prepare(c1);
    R* bitmap = c1.bitmaps;
    const R* bitmap2 = c2.bitmap ? c2.bitmap : zeroMask<R>();
    const uint16_t c1Colors = c1.colors;
    const uint16_t colors = c1Colors | (((uint16_t)1) << col);
    for (uint16_t cols = colors;
         cols;
         cols &= (cols - 1)) {
        col_t cur = colorTables.first[cols];
        R* b = memory.allocate<R>(c1Height);
        if ((((uint16_t)1) << cur) & c1Colors) {
            if (cur == col) {
                //cout << "col1 " << (int)cur << endl;
                orMask<R>(b, bitmap, bitmap2, height, height);
                if (width < c2.width) {
                    trimWidth<R>(b, width, height);
                }
            } else {
                //cout << "col2 " << (int)cur << " " << bitmap << " " << c2.bitmap << " " << bitmap2 << " " << (int)height<< endl;
                //printBitmap<R>(bitmap, width, height);
                //printBitmap<R>(bitmap2, width, height);
                andNotMask<R>(b, bitmap, bitmap2, height, height);
            }
            if (height < c1Height) {
                memcpy(b + height, bitmap + height, (c1Height - height) * sizeof(R));
            }
            bitmap += c1Height;
        } else {
            //cout << "col3 " << (int)cur << " " << bitmap2 << endl;
            memcpy(b, bitmap2, height * sizeof(R));
            if (width < c2.width) {
                trimWidth<R>(b, width, height);
            }
            if (height < c1Height) {
                memset(b + height, 0, (c1Height - height) * sizeof(R));
            }
        }
    }
    res.colors = colors;
}

template<int PAIRS, typename R> class OverlayMono: public Transform3<PAIRS, Image<R>, Image<R>, Mono<R>, Col> {
public:
    virtual bool couldBeSolution(const TransformTempl<PAIRS, Image<R> >* target) const {
        return isSameSize<PAIRS, Image<R>, Image<R> >(this->s1->r, target->r); //TODO colors
    }

    virtual bool isReasonable() const {
        const Col* c3 = this->s3->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            if ((col_t)c3[pair] < 0) {
                return false;
            }
        }
        return isSameSize<PAIRS, Image<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int pair) {
        const Image<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const col_t col = ensureCol(this->s3->r[pair]);
        Image<R> &res = this->r[pair];
        overlayMono<R>(res, c1, c2, col);
    }

    static OverlayMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        OverlayMono<PAIRS, R> *obj = memory.allocate<OverlayMono<PAIRS, R> >();
        obj->setData(data.img1, data.mono1, data.c1);
        return obj;
    }

    virtual ~OverlayMono() {};
};

template<int PAIRS, typename R> class OverlayOriginalColor: public Transform2<PAIRS, Image<R>, Image<R>, Mono<R> > {
public:
    virtual bool couldBeSolution(const TransformTempl<PAIRS, Image<R> >* target) const {
        return isSameSize<PAIRS, Image<R>, Image<R> >(this->s1->r, target->r); //TODO colors
    }

    virtual bool isReasonable() const {
        const Mono<R>* c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            if (c2[pair].color < 0) {
                return false;
            }
        }
        return isSameSize<PAIRS, Image<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int pair) {
        const Image<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const col_t col =  ensureCol(c2.color);
        /*cout << "PAIR " << pair << endl;
        c1.print();
        c2.print();
        cout << "color " << (int)col << endl;*/
        Image<R> &res = this->r[pair];
        overlayMono<R>(res, c1, c2, col);
    }

    static OverlayOriginalColor<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        OverlayOriginalColor<PAIRS, R> *obj = memory.allocate<OverlayOriginalColor<PAIRS, R> >();
        obj->setData(data.img1, data.mono1);
        return obj;
    }

    virtual ~OverlayOriginalColor() {};
};

template<int PAIRS, typename R> class ImageDifference: public Transform2<PAIRS, Image<R>, Image<R>, Image<R> > {
public:
    bool reversible;

    virtual bool couldBeSolution(const TransformTempl<PAIRS, Image<R> >* target) const {
        return isSameSize<PAIRS, Image<R>, Image<R> >(this->s1->r, target->r);
    }

    virtual bool isReasonable() const {
        return isSameSize<PAIRS, Image<R>, Image<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int pair) {
        const Image<R> &c1 = this->s1->r[pair];
        const Image<R> &c2 = this->s2->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        Image<R> &res = this->r[pair];
        res.prepare(c1);
        R* background = memory.allocate<R>(height);
        uint16_t colors = 1;
        if (width == c2.width || height == c2.height) {
            const R* background1 = c1.getBackground();
            const R* background2 = c2.getBackground();
            andNotMask<R>(background, background1, background2, height, height);
            reversible = memcmp(background, zeroMask<R>(), height * sizeof(R)) == 0;
            forColors2(&c1, &c2) {
                if (!col) {
                    continue;
                }
                R* b;
                if (!isBitmap1) {
                    b = NULL;
                } else {
                    if (!isBitmap2) {
                        b = memory.allocate<R>(height);
                        memcpy(b, bitmap1, height * sizeof(R));
                    } else {
                        MemState memState = memory.save();
                        b = memory.allocate<R>(height);
                        b = nullifyIfEmpty<R>(
                            andNotMask<R>(b, bitmap1, bitmap2, height, height),
                            height, memState);
                    }
                }
                if (b != NULL) {
                    colors |= (((uint16_t)1) << col);
                }
            }
        } /*else {
            cout << "ERROR Comparison of images of different sizes" << endl;
        }*/
        res.colors = colors;
        res.createBackground();
        /*cout << "diff" << endl;
        c1.print(0);
        c2.print(0);
        res.print(0);
        cout << "end diff" << endl;*/
    }

    static ImageDifference<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        ImageDifference<PAIRS, R> *obj = memory.allocate<ImageDifference<PAIRS, R> >();
        obj->setData(data.img1, data.img2);
        return obj;
    }

    virtual ~ImageDifference() {};
};

template<int PAIRS, typename R> class FindImage: public Transform2<PAIRS, RectList, Image<R>, Image<R> > {
public:
    virtual bool isReasonable() const {
        for (int pair = 0; pair < PAIRS; pair++) {
            const Image<R> &c1 = this->s1->r[pair];
            const Image<R> &c2 = this->s2->r[pair];
            if (c1.width < c2.width || c1.height < c2.height) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int pair) {
        const Image<R> &c1 = this->s1->r[pair];
        const Image<R> &c2 = this->s2->r[pair];
        RectList &res = this->r[pair];
        res.prepare();
        const int c2Width = c2.width;
        const int diffWidth = c1.width - c2Width;
        const int c1Height = c1.height;
        const int c2Height = c2.height;
        const int diffHeight = c1Height - c2Height;
        if (diffWidth < 0 || diffHeight < 0) {
            return;
        }

        const R* bitmaps1[COLORS];
        memset(bitmaps1, 0, sizeof(bitmaps1));
        const R* bitmaps2[COLORS];
        memset(bitmaps2, 0, sizeof(bitmaps2));
        forColors2(&c1, &c2) {
            if (!isBitmap1) {
                if (memcmp(bitmap2, zeroMask<R>(), c2Height * sizeof(R))) {
                    return;
                }
            }
            bitmaps1[col] = bitmap1;
            bitmaps2[col] = isBitmap2 ? bitmap2 : zeroMask<R>();
        }

        const R mask2 = bitmask<R>(c2Width);
        for (int y = 0; y < diffHeight; y++) {
            for (int x = 0; x < diffWidth; x++) {
                bool ok = true;
                for (int y2 = 0; ok && y2 < c2Height; y2++) {
                    const int y1 = y + y2;
                    for (int c = 1; c < COLORS; c++) {
                        if (bitmaps1[c]) {
                            const R row1 = bitmaps1[c][y1];
                            const R row2 = bitmaps2[c][y2];
                            if (((row1 >> x) & mask2) != row2) {
                                ok = false;
                                break;
                            }
                        }
                    }
                }
                if (ok) {
                    Rect * rect = res.newItem();
                    rect->x1 = x;
                    rect->y1 = y;
                    rect->x2 = x + c2Width;
                    rect->y2 = y + c2Height;
                }
            }
        }
    }

    static FindImage<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FindImage<PAIRS, R> *obj = memory.allocate<FindImage<PAIRS, R> >();
        obj->setData(data.img1, data.img2);
        return obj;
    }

    virtual ~FindImage() {};
};

template<int PAIRS, typename R> class CopyRectImage: public Transform3<PAIRS, Image<R>, Image<R>, Image<R>, Rect> {
public:
    virtual bool couldBeSolution(const TransformTempl<PAIRS, Image<R> >* target) const {
        return isSameSize<PAIRS, Image<R>, Image<R> >(this->s1->r, target->r);
    }

    virtual bool isReasonable() const {
        if (this->s1 == this->s2) {
            return false;
        }

        for (int pair = 0; pair < PAIRS; pair++) {
            const Image<R>& c2 = this->s2->r[pair];
            const Rect c1Rect = this->s1->r[pair].getRect();
            const Rect c3 = intersection(intersection(this->s3->r[pair], c1Rect), c2.getRect());
            if (!c3.isEmpty() && !(c3 == c1Rect)) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int pair) {
        const Image<R>& c1 = this->s1->r[pair];
        const int height = c1.height;
        const Image<R>& c2 = this->s2->r[pair];
        const Rect c3 = intersection(intersection(this->s3->r[pair], c1.getRect()), c2.getRect());
        Image<R> &res = this->r[pair];
        res.prepare(c1);
        uint16_t colors = 0;
        forColors2(&c1, &c2) {
            R* b = copyRect<R>((isBitmap1 ? bitmap1 : NULL), (isBitmap2 ? bitmap2 : NULL), c3, height);
            if (b != NULL) {
                colors |= (((uint16_t)1) << col);
            }
        }
        res.colors = colors;
    }

    static CopyRectImage<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CopyRectImage<PAIRS, R> *obj = memory.allocate<CopyRectImage<PAIRS, R> >();
        obj->setData(data.img1, data.img2, data.r1);
        return obj;
    }

    virtual ~CopyRectImage() {};
};

template<int PAIRS, typename R> class CropImage: public Transform2<PAIRS, Image<R>, Image<R>, Rect> {
public:
    virtual bool couldBeSolution(const TransformTempl<PAIRS, Image<R> >* target) const {
        const Image<R> *c1 = this->s1->r;
        const Rect *c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            const Rect r1 = c1[pair].getRect();
            const Rect& r2 = c2[pair];
            if (r1.x2 - r1.x1 != r2.x2 - r2.x1 || r1.y2 - r1.y2 != r2.y2 - r2.y1) {
                return false;
            }
        }
        return true;
    }

    virtual bool isReasonable() const {
        for (int pair = 0; pair < PAIRS; pair++) {
            const Rect c1 = this->s1->r[pair].getRect();
            const Rect c2 = this->s2->r[pair];
            const Rect c3 = intersection(c1, c2);
            if (!c3.isEmpty() && !(c3 == c1)) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int pair) {
        const Image<R>& c1 = this->s1->r[pair];
        const Rect c2 = this->s2->r[pair];
        const Rect c3 = intersection(c1.getRect(), c2);
        const int width = c3.x2 - c3.x1;
        const int height = c3.y2 - c3.y1;
        Image<R> &res = this->r[pair];
        res.prepare(width, height);
        const R mask = bitmask<R>(width);
        forColors(&c1) {
            R* rbitmap = memory.allocate<R>(height);
            for (int y = 0; y < height; y++) {
                rbitmap[y] = ((bitmap[c3.y1 + y] >> c3.x1) & mask);
            }
        }
        res.colors = c1.colors;
    }

    static CropImage<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CropImage<PAIRS, R> *obj = memory.allocate<CropImage<PAIRS, R> >();
        obj->setData(data.img1, data.r1);
        return obj;
    }

    virtual ~CropImage() {};
};

template<int PAIRS, typename R> class ColorChannel: public Transform2<PAIRS, Mono<R>, Image<R>, Col> {
public:
    virtual bool isReasonable() const {
        const Image<R> *c1 = this->s1->r;
        const Col *c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            const col_t col = c2[pair];
            if (c1[pair].isColor(col)) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int pair) {
        const Image<R>& c1 = this->s1->r[pair];
        const col_t c2 = this->s2->r[pair];
        Mono<R> &res = this->r[pair];
        const int height = c1.height;
        if (!c1.isColor(c2)) {
            res.prepareEmpty(c1.width, height, c2);
        } else {
            res.prepare(c1.width, height, c2);
            forColors(&c1) {
                if (currentColor == c2) {
                    memcpy(res.bitmap, bitmap, height * sizeof(R));
                    break;
                }
            }
        }
    }

    static ColorChannel<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        ColorChannel<PAIRS, R> *obj = memory.allocate<ColorChannel<PAIRS, R> >();
        obj->setData(data.img1, data.c1);
        return obj;
    }

    virtual ~ColorChannel() {};
};

template<int PAIRS, typename R> class ReplaceColor: public Transform3<PAIRS, Image<R>, Image<R>, Col, Col> {
public:
    virtual bool couldBeSolution(const TransformTempl<PAIRS, Image<R> >* target) const {
        const Image<R>* imgs = this->s1->r;
        if (!isSameSize<PAIRS, Image<R>, Image<R> >(imgs, target->r)) {
            return false;
        }
        const Col *c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            const col_t col2 = c2[pair];
            if (imgs[pair].isColor(col2)) {
                return false;
            }
        }
        const Col *c3 = this->s3->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            const col_t col3 = c3[pair];
            if (imgs[pair].isColor(col3)) {
                return true;
            }
        }
        return false;
    }

    virtual bool isReasonable() const {
        const Col *c2 = this->s2->r;
        const Col *c3 = this->s3->r;
        if (c2 == c3) {
            return false;
        }
        const Image<R>* c1 = this->s1->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            const col_t col2 = c2[pair];
            const col_t col3 = ensureCol(c3[pair]);
            if (col2 != col3 && c1[pair].isColor(col2)) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int pair) {
        const Image<R>& c1 = this->s1->r[pair];
        const col_t c2 = ensureCol(this->s2->r[pair]);
        const col_t c3 = ensureCol(this->s3->r[pair]);
        Image<R> &res = this->r[pair];
        const int height = c1.height;
        res.prepare(c1);
        const R* c1Bitmaps[COLORS];
        c1.decomposeColors(c1Bitmaps);
        uint16_t colors = 0;
        uint16_t mask = 1;
        for (col_t c = 0; c < COLORS; c++) {
            R* b = NULL;
            if (c == c3 && c1Bitmaps[c2]) {
                if (c1Bitmaps[c3]) {
                    b = memory.allocate<R>(height);
                    orMask<R>(b, c1Bitmaps[c2], c1Bitmaps[c3], height, height);
                } else {
                    b = cloneMask<R>(c1Bitmaps[c2], height);
                }
            } else if (c != c2 && c1Bitmaps[c]) {
                b = cloneMask<R>(c1Bitmaps[c], height);
            }
            if (b) {
                colors |= mask;
            }
            mask <<= 1;
        }
        res.colors = colors;
    }

    static ReplaceColor<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        ReplaceColor<PAIRS, R> *obj = memory.allocate<ReplaceColor<PAIRS, R> >();
        obj->setData(data.img1, data.c1, data.c2);
        return obj;
    }

    virtual ~ReplaceColor() {};
};

template<int PAIRS, typename R> class ReplaceColorMono: public Transform2<PAIRS, Mono<R>, Mono<R>, Col > {
public:
    virtual void recalc(const int pair) {
        const Mono<R>& c1 = this->s1->r[pair];
        const col_t c2 = this->s2->r[pair];
        if (c1.bitmap) {
            R* res = this->r[pair].prepare(c1.width, c1.height, c2);
            memcpy(res, c1.bitmap, c1.height * sizeof(R));
        } else {
            this->r[pair].prepareEmpty(c1.width, c1.height, c2);
        }
    }

    static ReplaceColorMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        ReplaceColorMono<PAIRS, R> *obj = memory.allocate<ReplaceColorMono<PAIRS, R> >();
        obj->setData(data.mono1, data.c1);
        return obj;
    }

    virtual ~ReplaceColorMono() {};
};

template<int PAIRS, typename R> class NotBackground: public Transform1<PAIRS, Mono<R>, Image<R> > {
public:
    virtual void recalc(const int pair) {
        const Image<R>& c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        R* res = this->r[pair].prepare(width, height, c1.guessColor());
        notMask<R>(res, c1.getBackground(), width, height);
    }

    static NotBackground<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        NotBackground<PAIRS, R> *obj = memory.allocate<NotBackground<PAIRS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~NotBackground() {};
};

template<int PAIRS, typename R> class Source3x3: public Source<PAIRS, Mono<R> > {
public:
    Source3x3(const R r1, const R r2, const R r3): Source<PAIRS, Mono<R> >() {
        for (int pair = 0; pair < PAIRS; pair++) {
            Mono<R>* mono = memory.allocate<Mono<R> >();
            mono->setData3x3(r1, r2, r3);
            this->setData(pair, mono);
        }
    }
};

template<int PAIRS, typename R> class Square3x3: public Source3x3<PAIRS, R> {
public:
    Square3x3():
        Source3x3<PAIRS, R>(7, 7, 7) {
    }

    virtual ~Square3x3() {};
};

template<int PAIRS, typename R> class EmptySquare3x3: public Source3x3<PAIRS, R> {
public:
    EmptySquare3x3():
        Source3x3<PAIRS, R>(7, 5, 7) {
    }

    virtual ~EmptySquare3x3() {};
};

template<int PAIRS, typename R> class Diamond3x3: public Source3x3<PAIRS, R> {
public:
    Diamond3x3():
        Source3x3<PAIRS, R>(2, 5, 2) {
    }

    virtual ~Diamond3x3() {};
};

template<int PAIRS, typename R> class Cross3x3: public Source3x3<PAIRS, R> {
public:
    Cross3x3():
        Source3x3<PAIRS, R>(2, 7, 2) {
    }

    virtual ~Cross3x3() {};
};

template<int PAIRS, typename R> class Skew3x3: public Source3x3<PAIRS, R> {
public:
    Skew3x3():
        Source3x3<PAIRS, R>(5, 2, 5) {
    }

    virtual ~Skew3x3() {};
};

template<int PAIRS, typename R> class Corners3x3: public Source3x3<PAIRS, R> {
public:
    Corners3x3():
        Source3x3<PAIRS, R>(5, 0, 5) {
    }

    virtual ~Corners3x3() {};
};

template<int PAIRS, typename R> class Horizontal3x3: public Source3x3<PAIRS, R> {
public:
    Horizontal3x3():
        Source3x3<PAIRS, R>(0, 7, 0) {
    }

    virtual ~Horizontal3x3() {};
};

template<int PAIRS, typename R> class Vertical3x3: public Source3x3<PAIRS, R> {
public:
    Vertical3x3():
        Source3x3<PAIRS, R>(2, 2, 2) {
    }

    virtual ~Vertical3x3() {};
};

template<int PAIRS, typename R> class AndMono: public Transform2<PAIRS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<PAIRS, Mono<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const col_t col1 = c1.color;
        const col_t col2 = c2.color;
        const num_t width = max(c1.width, c2.width);
        const num_t height = min(c1.height, c2.height);
        col_t col = col1 == col2 ? col1 : -1;
        if (!c1.bitmap || !c2.bitmap) {
            this->r[pair].prepareEmpty(width, height, col);
        } else {
            MemState memState = memory.save();
            R* res = this->r[pair].prepare(width, height, col);
            this->r[pair].bitmap = nullifyIfEmpty<R>(andMask<R>(res,
                c1.bitmap ? c1.bitmap : zeroMask<R>(),
                c2.bitmap ? c2.bitmap : zeroMask<R>(),
                height), height, memState);
        }
    }

    static AndMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        AndMono<PAIRS, R> *obj = memory.allocate<AndMono<PAIRS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~AndMono() {};
};

template<int PAIRS, typename R> class AndNotMono: public Transform2<PAIRS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<PAIRS, Mono<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const col_t col1 = c1.color;
        const col_t col2 = c2.color;
        const num_t width = max(c1.width, c2.width);
        const num_t height = c1.height;
        col_t col = col1 == col2 ? col1 : -1;
        if (!c1.bitmap || !c2.bitmap) {
            this->r[pair].prepareEmpty(width, height, col);
        } else {
            MemState memState = memory.save();
            R* res = this->r[pair].prepare(width, height, col);
            this->r[pair].bitmap = nullifyIfEmpty<R>(andNotMask<R>(res,
                c1.bitmap ? c1.bitmap : zeroMask<R>(),
                c2.bitmap ? c2.bitmap : zeroMask<R>(),
                height, c2.height), height, memState);
        }
    }

    static AndNotMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        AndNotMono<PAIRS, R> *obj = memory.allocate<AndNotMono<PAIRS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~AndNotMono() {};
};

template<int PAIRS, typename R> class OrMono: public Transform2<PAIRS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<PAIRS, Mono<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const col_t col1 = c1.color;
        const col_t col2 = c2.color;
        const num_t width = max(c1.width, c2.width);
        const num_t height = max(c1.height, c2.height);
        col_t col = col1 == col2 ? col1 : -1;
        MemState memState = memory.save();
        R* res = this->r[pair].prepare(width, height, col);
        this->r[pair].bitmap = nullifyIfEmpty<R>(orMask<R>(res,
            c1.bitmap ? c1.bitmap : zeroMask<R>(),
            c2.bitmap ? c2.bitmap : zeroMask<R>(),
            c1.height, c2.height), height, memState);
    }

    static OrMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        OrMono<PAIRS, R> *obj = memory.allocate<OrMono<PAIRS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~OrMono() {};
};

template<int PAIRS, typename R> class XorMono: public Transform2<PAIRS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<PAIRS, Mono<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const col_t col1 = c1.color;
        const col_t col2 = c2.color;
        const num_t width = max(c1.width, c2.width);
        const num_t height = max(c1.height, c2.height);
        col_t col = col1 == col2 ? col1 : -1;
        if (!c1.bitmap || !c2.bitmap) {
            this->r[pair].prepareEmpty(width, height, col);
        } else {
            MemState memState = memory.save();
            R* res = this->r[pair].prepare(width, height, col);
            this->r[pair].bitmap = nullifyIfEmpty<R>(xorMask<R>(res,
                c1.bitmap ? c1.bitmap : zeroMask<R>(),
                c2.bitmap ? c2.bitmap : zeroMask<R>(),
                c1.height, c2.height), height, memState);
        }
    }

    static XorMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        XorMono<PAIRS, R> *obj = memory.allocate<XorMono<PAIRS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~XorMono() {};
};

template<int PAIRS, typename R> class Negative: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return !dynamic_cast<Negative*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R>& c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        R* res = this->r[pair].prepare(c1);
        notMask<R>(res, c1Bitmap ? c1Bitmap : zeroMask<R>(), width, height);
    }

    static Negative<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Negative<PAIRS, R> *obj = memory.allocate<Negative<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Negative() {};
};

template<int PAIRS, typename R> class Dilation: public Transform1<PAIRS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        return (prev | (cur << 1) | (cur >> 1) | next) &~ cur;
    }

public:
    virtual void recalc(const int pair) {
        this->r[pair].localFilter(this->s1->r[pair], kernel);
    }

    static Dilation<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Dilation<PAIRS, R> *obj = memory.allocate<Dilation<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Dilation() {};
};

template<int PAIRS, typename R> class Dilation2: public Transform1<PAIRS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        const R v = prev | cur | next;
        return ((v << 1) | v | (v >> 1)) &~ cur;
    }

public:
    virtual void recalc(const int pair) {
        this->r[pair].localFilter(this->s1->r[pair], kernel);
    }

    static Dilation2<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Dilation2<PAIRS, R> *obj = memory.allocate<Dilation2<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Dilation2() {};
};

template<int PAIRS, typename R> class Erosion: public Transform1<PAIRS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        return prev & (cur >> 1) & (cur << 1) & next;
    }

public:
    virtual void recalc(const int pair) {
        this->r[pair].localFilter2(this->s1->r[pair], kernel);
    }

    static Erosion<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Erosion<PAIRS, R> *obj = memory.allocate<Erosion<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Erosion() {};
};


//From: https://www.geeksforgeeks.org/reverse-bits-using-lookup-table-in-o1-time/
#define R2(n)     n,     n + 2*64,     n + 1*64,     n + 3*64 
#define R4(n) R2(n), R2(n + 2*16), R2(n + 1*16), R2(n + 3*16) 
#define R6(n) R4(n), R4(n + 2*4 ), R4(n + 1*4 ), R4(n + 3*4 ) 
template<typename R> R reverseBits(R x, const int width) {
    static const unsigned int lookupTable[256] = { R6(0), R6(2), R6(1), R6(3) };
    if (width <= 8) {
        return lookupTable[x] >> (8 - width);
    } else if (width <= 16) {
        return (lookupTable[x >> 8] | (lookupTable[x & 0xff] << 8)) >> (16 - width);
    } else {
        return (lookupTable[x & 0xff] << 24 |  
                lookupTable[(x >> 8) & 0xff] << 16 |    
                lookupTable[(x >> 16) & 0xff] << 8 | 
                lookupTable[(x >> 24) & 0xff]
            ) >> (32 - width);
    }
};

template<int PAIRS, typename R> class VerticalFlip;
template<int PAIRS, typename R> class RotateLeft;
template<int PAIRS, typename R> class RotateRight;
template<int PAIRS, typename R> class Rotate180;

template<int PAIRS, typename R> class HorizontalFlip: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<HorizontalFlip<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<VerticalFlip<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<RotateLeft<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<RotateRight<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<Rotate180<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        //c1.print(pair);
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            for (int y = 0; y < height; y++) {
                //cout << c1Bitmap << " " << res << " " << y << " " << height << endl;
                //cout << " " << c1Bitmap[y] << endl;
                res[y] = reverseBits<R>(c1Bitmap[y], width);
            }
        }
    }

    static HorizontalFlip<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        HorizontalFlip<PAIRS, R> *obj = memory.allocate<HorizontalFlip<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~HorizontalFlip() {};
};

template<int PAIRS, typename R> class VerticalFlip: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<HorizontalFlip<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<VerticalFlip<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<RotateLeft<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<RotateRight<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<Rotate180<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            int height1 = height - 1;
            for (int y = 0; y <= height1; y++) {
                res[y] = c1Bitmap[height1 - y];
            }
        }
    }

    static VerticalFlip<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        VerticalFlip<PAIRS, R> *obj = memory.allocate<VerticalFlip<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~VerticalFlip() {};
};

template<int PAIRS, typename R> class RotateLeft: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<RotateLeft<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<RotateRight<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<Rotate180<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(height, width, c1.color);
        } else {
            R *res = this->r[pair].prepare(height, width, c1.color);
            memset(res, 0, width * sizeof(R));
            const R mask = ((R) 1) << (width - 1);
            const R mask2 = ((R) 1) << (height - 1);
            for (int y = 0; y < height; y++) {
                R w = c1Bitmap[y];
                for (int x = 0; x < width; x++) {
                    res[x] >>= 1;
                    if (w & mask) {
                        res[x] += mask2;
                    }
                    w <<= 1;
                }
            }
        }
    }

    static RotateLeft<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RotateLeft<PAIRS, R> *obj = memory.allocate<RotateLeft<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~RotateLeft() {};
};

template<int PAIRS, typename R> class RotateRight: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<RotateLeft<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<RotateRight<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<Rotate180<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(height, width, c1.color);
        } else {
            R *res = this->r[pair].prepare(height, width, c1.color);
            memset(res, 0, width * sizeof(R));
            for (int y = 0; y < height; y++) {
                R w = c1Bitmap[y];
                for (int x = 0; x < width; x++) {
                    res[x] = (res[x] << 1) | (w & 1);
                    w >>= 1;
                }
            }
        }
    }

    static RotateRight<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RotateRight<PAIRS, R> *obj = memory.allocate<RotateRight<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~RotateRight() {};
};

template<int PAIRS, typename R> class Rotate180: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<HorizontalFlip<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<VerticalFlip<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<RotateLeft<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<RotateRight<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<Rotate180<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            int height1 = height - 1;
            for (int y = 0; y < height; y++) {
                res[y] = reverseBits<R>(c1Bitmap[height1 - y], width);
            }
        }
    }

    static Rotate180<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Rotate180<PAIRS, R> *obj = memory.allocate<Rotate180<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Rotate180() {};
};

template<int PAIRS, typename R> class CycleUp;

template<int PAIRS, typename R> class CycleDown: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<CycleUp<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            if (height > 0) {
                res[0] = c1Bitmap[height - 1];
                memcpy(res + 1, c1Bitmap, (height - 1) * sizeof(R));
            }
        }
    }

    static CycleDown<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CycleDown<PAIRS, R> *obj = memory.allocate<CycleDown<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~CycleDown() {};
};

template<int PAIRS, typename R> class CycleUp: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<CycleDown<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            if (height > 0) {
                res[height - 1] = c1Bitmap[0];
                memcpy(res, c1Bitmap + 1, (height - 1) * sizeof(R));
            }
        }
    }

    static CycleUp<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CycleUp<PAIRS, R> *obj = memory.allocate<CycleUp<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~CycleUp() {};
};

template<int PAIRS, typename R> class CycleRight;

template<int PAIRS, typename R> class CycleLeft: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<CycleUp<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<CycleDown<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<CycleRight<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            const num_t width1 = width - 1;
            for (int y = 0; y < height; y++) {
                const R val = c1Bitmap[y];
                res[y] = (val >> 1) | ((val & 1) << width1);
            }
        }
    }

    static CycleLeft<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CycleLeft<PAIRS, R> *obj = memory.allocate<CycleLeft<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~CycleLeft() {};
};

template<int PAIRS, typename R> class CycleRight: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<CycleUp<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<CycleDown<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<CycleLeft<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            const num_t width1 = width - 1;
            const R mask = bitmask<R>(width);
            for (int y = 0; y < height; y++) {
                const R val = c1Bitmap[y];
                res[y] = ((val << 1) & mask) | (val >> width1);
            }
        }
    }

    static CycleRight<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CycleRight<PAIRS, R> *obj = memory.allocate<CycleRight<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~CycleRight() {};
};

template<int PAIRS, typename R> class MoveDown: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            if (height > 0) {
                res[0] = 0;
                memcpy(res + 1, c1Bitmap, (height - 1) * sizeof(R));
            }
        }
    }

    static MoveDown<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MoveDown<PAIRS, R> *obj = memory.allocate<MoveDown<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveDown() {};
};

template<int PAIRS, typename R> class MoveUp: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            if (height > 0) {
                res[height - 1] = 0;
                memcpy(res, c1Bitmap + 1, (height - 1) * sizeof(R));
            }
        }
    }

    static MoveUp<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MoveUp<PAIRS, R> *obj = memory.allocate<MoveUp<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveUp() {};
};

template<int PAIRS, typename R> class MoveLeft: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R>& c1 = this->s1->r[pair];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            for (int y = 0; y < height; y++) {
                res[y] = (c1Bitmap[y] >> 1);
            }
        }
    }

    static MoveLeft<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MoveLeft<PAIRS, R> *obj = memory.allocate<MoveLeft<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveLeft() {};
};

template<int PAIRS, typename R> class MoveRight: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R>& c1 = this->s1->r[pair];
        const int width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            const R mask = bitmask<R>(width);
            for (int y = 0; y < height; y++) {
                res[y] = (c1Bitmap[y] << 1) & mask;
            }
        }
    }

    static MoveRight<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MoveRight<PAIRS, R> *obj = memory.allocate<MoveRight<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveRight() {};
};

template<int PAIRS, typename R> class MoveDownEnlarge: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<MoveUp<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<MoveLeft<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<MoveRight<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<MoveDown<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1.width, height + 1, c1.color);
        } else {
            R *res = this->r[pair].prepare(c1.width, height + 1, c1.color);
            res[0] = 0;
            memcpy(res + 1, c1Bitmap, height * sizeof(R));
        }
    }

    static MoveDownEnlarge<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MoveDownEnlarge<PAIRS, R> *obj = memory.allocate<MoveDownEnlarge<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveDownEnlarge() {};
};

template<int PAIRS, typename R> class MoveRightEnlarge: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<MoveUp<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<MoveLeft<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<MoveRight<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<MoveDown<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<MoveDownEnlarge<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R>& c1 = this->s1->r[pair];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1.width + 1, height, c1.color);
        } else {
            R *res = this->r[pair].prepare(c1.width + 1, height, c1.color);
            for (int y = 0; y < height; y++) {
                res[y] = (c1Bitmap[y] << 1);
            }
        }
    }

    static MoveRightEnlarge<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MoveRightEnlarge<PAIRS, R> *obj = memory.allocate<MoveRightEnlarge<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveRightEnlarge() {};
};

template<int PAIRS, typename R> class LineDown: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            R cur = 0;
            for (int y = 0; y < height; y++) {
                res[y] = cur |= c1Bitmap[y];
            }
        }
    }

    static LineDown<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        LineDown<PAIRS, R> *obj = memory.allocate<LineDown<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~LineDown() {};
};

template<int PAIRS, typename R> class LineRightDown: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            R cur = 0;
            const R mask = bitmask<R>(width);
            for (int y = 0; y < height; y++) {
                cur |= c1Bitmap[y];
                res[y] = cur;
                cur = ((cur << 1) & mask);
            }
        }
    }

    static LineRightDown<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        LineRightDown<PAIRS, R> *obj = memory.allocate<LineRightDown<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~LineRightDown() {};
};

template<int PAIRS, typename R> class Isolated;

template<int PAIRS, typename R> class IsolatedHV: public Transform1<PAIRS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        return cur & ~(prev | next | (cur >> 1) | (cur << 1)); 
    }

public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<Isolated<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<IsolatedHV<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        this->r[pair].localFilter2(this->s1->r[pair], kernel);
    }

    static IsolatedHV<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        IsolatedHV<PAIRS, R> *obj = memory.allocate<IsolatedHV<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~IsolatedHV() {};
};

template<int PAIRS, typename R> class Isolated: public Transform1<PAIRS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        const R vert = cur | prev | next;
        return cur & ~(prev | next | (vert >> 1) | (vert << 1)); 
    }

public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<Isolated<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<IsolatedHV<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        this->r[pair].localFilter2(this->s1->r[pair], kernel);
    }

    static Isolated<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Isolated<PAIRS, R> *obj = memory.allocate<Isolated<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Isolated() {};
};

template<int PAIRS, typename R> class BaloonsUp: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<BaloonsUp<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const int width = c1.width;
        const int height = c1.height;
        if (!c1.bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            uint8_t histogram[width];
            const R *c1Bitmap = c1.bitmap;
            R *res = this->r[pair].prepare(c1);
            memset(histogram, 0, sizeof(histogram));
            for (int y = 0; y < height; y++) {
                R cur = c1Bitmap[y];
                for (int x = 0; x < width; x++) {
                    if (cur & 1) {
                        histogram[x]++;
                    }
                    cur >>= 1;
                }
            }
            for (int y = 0; y < height; y++) {
                R cur = 0;
                for (int x = width - 1; x >= 0; x--) {
                    cur <<= 1;
                    if (histogram[x] > y) {
                        cur++;
                    }
                }
                res[y] = cur;                        
            }
        }
    }

    static BaloonsUp<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        BaloonsUp<PAIRS, R> *obj = memory.allocate<BaloonsUp<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~BaloonsUp() {};
};

template<int PAIRS, typename R> class Find3x3: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<Isolated<PAIRS, R>*>(this->s1) &&
            !dynamic_cast<Find3x3<PAIRS, R>*>(this->s1);
    }
};

template<int PAIRS, typename R> class FindSquare3x3: public Find3x3<PAIRS, R>  {
    static R kernel(R prev, R cur, R next) {
        const R vert = cur & prev & next;
        return vert & (vert >> 1) & (vert << 1); 
    }

public:
    virtual void recalc(const int pair) {
        this->r[pair].localFilter2(this->s1->r[pair], kernel);
    }

    static FindSquare3x3<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FindSquare3x3<PAIRS, R> *obj = memory.allocate<FindSquare3x3<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindSquare3x3() {};
};

template<int PAIRS, typename R> class FindEmptySquare3x3: public Transform1<PAIRS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        const R vert = prev & cur & next;
        return prev & ~cur & next & (vert >> 1) & (vert << 1); 
    }

public:
    virtual void recalc(const int pair) {
        this->r[pair].localFilter2(this->s1->r[pair], kernel);
    }

    static FindEmptySquare3x3<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FindEmptySquare3x3<PAIRS, R> *obj = memory.allocate<FindEmptySquare3x3<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindEmptySquare3x3() {};
};

template<int PAIRS, typename R> class FindDiamond3x3: public Find3x3<PAIRS, R> {
    static R kernel(R prev, R cur, R next) {
        return prev & ~cur & next & (cur >> 1) & (cur << 1); 
    }

public:
    virtual void recalc(const int pair) {
        this->r[pair].localFilter2(this->s1->r[pair], kernel);
    }

    static FindDiamond3x3<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FindDiamond3x3<PAIRS, R> *obj = memory.allocate<FindDiamond3x3<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindDiamond3x3() {};
};

template<int PAIRS, typename R> class FindCross3x3: public Find3x3<PAIRS, R> {
    static R kernel(R prev, R cur, R next) {
        return prev & cur & next & (cur >> 1) & (cur << 1); 
    }

public:
    virtual void recalc(const int pair) {
        this->r[pair].localFilter2(this->s1->r[pair], kernel);
    }

    static FindCross3x3<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FindCross3x3<PAIRS, R> *obj = memory.allocate<FindCross3x3<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindCross3x3() {};
};

template<int PAIRS, typename R> class FindSkew3x3: public Find3x3<PAIRS, R> {
    static R kernel(R prev, R cur, R next) {
        const R vert = prev & ~cur & next;
        return ~prev & cur & ~next & (vert >> 1) & (vert << 1); 
    }

public:
    virtual void recalc(const int pair) {
        this->r[pair].localFilter2(this->s1->r[pair], kernel);
    }

    static FindSkew3x3<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FindSkew3x3<PAIRS, R> *obj = memory.allocate<FindSkew3x3<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindSkew3x3() {};
};

template<int PAIRS, typename R> class CompleteSquare2x2: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const int width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            R cur = c1Bitmap[0];
            R prev;
            if (height) {
                res[0] = 0;
                for (int y = 1; y < height; y++) {
                    prev = cur;
                    cur = c1Bitmap[y];
                    const R o = prev | cur;
                    const R a = prev & cur;
                    const R add1 = o & (a >> 1);
                    const R add2 = o & (a << 1);
                    const R add = add1 | (add1 << 1) | add2 | (add2 >> 1);
                    res[y - 1] |= add;
                    res[y] = add;
                }
            }
        }
    }

    static CompleteSquare2x2<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CompleteSquare2x2<PAIRS, R> *obj = memory.allocate<CompleteSquare2x2<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~CompleteSquare2x2() {};
};

template<typename R> Rect getWhiteRect(const R* bitmap, num_t height) {
    int y = 0;
    int y1 = -1;
    int y2;
    if (bitmap != NULL) {
        for (; y < height; y++) {
            if (bitmap[y] != ((R) 0)) {
                y1 = y;
                break;
            }
        }
    }
    if (y1 < 0) {
        Rect rect;
        rect.x1 = 0;
        rect.x2 = 0;
        rect.y1 = 0;
        rect.y2 = 0;
        return rect;
    }
    R o = 0;
    for (; y < height; y++) {
        const R cur = bitmap[y];
        o |= cur;
        if (cur != (R)0) {
            y2 = y;
        }
    }
    int x1, width;
    for (x1 = 0; (o & 1) == 0; x1++) {
        o >>= 1;
    }
    for (width = 0; o != (R)0; width++) {
        o >>= 1;
    }

    Rect rect;
    rect.x1 = x1;
    rect.x2 = x1 + width;
    rect.y1 = y1;
    rect.y2 = y2 + 1;
    return rect;
};

template<int PAIRS, typename R> class BoundsWhite: public Transform1<PAIRS, Rect, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        this->r[pair] = getWhiteRect<R>(c1.bitmap, c1.height);
    }

    static BoundsWhite<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        BoundsWhite<PAIRS, R> *obj = memory.allocate<BoundsWhite<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~BoundsWhite() {};
};

template<typename R> Rect trimBlack(Mono<R> &mono, const R* c1Bitmap, int c1Height, col_t color) {
    const Rect rect = getWhiteRect<R>(c1Bitmap, c1Height);
    if (rect.isEmpty()) {
        mono.prepareEmpty(0, 0, color);
        return rect;
    }

    const int width = rect.x2 - rect.x1;
    const int height = rect.y2 - rect.y1;
    R* res = mono.prepare(width, height, color);
    if (rect.x1) {
        for (int y = 0; y < height; y++) {
            res[y] = c1Bitmap[y + rect.y1] >> rect.x1;
        }
    } else {
        memcpy(res, c1Bitmap + rect.y1, height * sizeof(R));
    }
    return rect;
}

template<int PAIRS, typename R> class TrimBlack: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<TrimBlack<PAIRS, R>*>(this->s1);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        trimBlack<R>(this->r[pair], c1.bitmap, c1.height, c1.color);
    }

    static TrimBlack<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        TrimBlack<PAIRS, R> *obj = memory.allocate<TrimBlack<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~TrimBlack() {};
};

template<int PAIRS, typename R> class ConstImage: public Transform2<PAIRS, Image<R>, Rect, Col> {
public:
    virtual bool isReasonable() const {
        const Rect* c1 = this->s1->r;
        const Col* c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            if (!c1[pair].isEmpty() || c2[pair] < 0) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int pair) {
        const Rect c1 = this->s1->r[pair];
        const col_t c2 = ensureCol(this->s2->r[pair]);
        const int width = c1.width();
        const int height = c1.height();
        Image<R> &img = this->r[pair];
        img.prepare(width, height);

        const R mask = bitmask<R>(width);
        R* res = memory.allocate<R>(height);
        for (int y = 0; y < height; y++) {
            res[y] = mask;
        }

        img.colors = (((uint16_t)1) << c2);
    }

    static ConstImage<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        ConstImage<PAIRS, R> *obj = memory.allocate<ConstImage<PAIRS, R> >();
        obj->setData(data.r1, data.c1);
        return obj;
    }

    virtual ~ConstImage() {};
};

template<int PAIRS, typename R> class BlackMono: public Transform1<PAIRS, Mono<R>, Rect> {
public:
    virtual bool isReasonable() const {
        const Rect* c1 = this->s1->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            if (!c1[pair].isEmpty()) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int pair) {
        const Rect c1 = this->s1->r[pair];
        this->r[pair].prepareEmpty(c1.width(), c1.height(), -1);
    }

    static BlackMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        BlackMono<PAIRS, R> *obj = memory.allocate<BlackMono<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~BlackMono() {};
};

template<int PAIRS, typename R> class WhiteMono: public Transform1<PAIRS, Mono<R>, Rect> {
public:
    virtual bool isReasonable() const {
        const Rect* c1 = this->s1->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            if (!c1[pair].isEmpty()) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int pair) {
        const Rect c1 = this->s1->r[pair];
        const int width = c1.width();
        const int height = c1.height();
        R* res = this->r[pair].prepare(width, height, -1);
        const R mask = bitmask<R>(width);
        for (int y = 0; y < height; y++) {
            res[y] = mask;
        }
    }

    static WhiteMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        WhiteMono<PAIRS, R> *obj = memory.allocate<WhiteMono<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~WhiteMono() {};
};

template<int PAIRS, typename R> class GetColorAt: public Transform2<PAIRS, Col, Image<R>, Pos> {
public:
    virtual bool isReasonable() const {
        const Image<R>* c1 = this->s1->r;
        const Pos* c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            int x = c2->x;
            int y = c2->y;
            if (x < 0 || y < 0 || x >= c1[pair].width || y >= c1[pair].height) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int pair) {
        const Image<R>* c1 = this->s1->r;
        const Pos* c2 = this->s2->r;
        this->r[pair].v = c1->getColorAt(c2->x, c2->y);
    }

    static GetColorAt<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        GetColorAt<PAIRS, R> *obj = memory.allocate<GetColorAt<PAIRS, R> >();
        obj->setData(data.img1, data.p1);
        return obj;
    }

    virtual ~GetColorAt() {};
};

template<int PAIRS, typename R> class StripesH: public Transform2<PAIRS, Mono<R>, Rect, Col> {
public:
    virtual void recalc(const int pair) {
        const Rect c1 = this->s1->r[pair];
        const col_t c2 = this->s2->r[pair];
        const int width = c1.width();
        const int height = c1.height();
        R* res = this->r[pair].prepare(width, height, c2);
        R mask = bitmask<R>(width);
        memset(res, 0, height * sizeof(R));
        for (int y = 0; y < height; y += 2) {
            res[y] = mask;
        }
    }

    static StripesH<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        StripesH<PAIRS, R> *obj = memory.allocate<StripesH<PAIRS, R> >();
        obj->setData(data.r1, data.c1);
        return obj;
    }

    virtual ~StripesH() {};
};

template<int PAIRS, typename R> class StripesV: public Transform2<PAIRS, Mono<R>, Rect, Col> {
public:
    virtual void recalc(const int pair) {
        const Rect c1 = this->s1->r[pair];
        const col_t c2 = this->s2->r[pair];
        const int width = c1.width();
        const int height = c1.height();
        R* res = this->r[pair].prepare(width, height, c2);
        R mask = 0;
        for (int x = 0; x < width; x += 2) {
            mask <<= 2;
            mask++;
        }
        for (int y = 0; y < height; y++) {
            res[y] = mask;
        }
    }

    static StripesV<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        StripesV<PAIRS, R> *obj = memory.allocate<StripesV<PAIRS, R> >();
        obj->setData(data.r1, data.c1);
        return obj;
    }

    virtual ~StripesV() {};
};

template<int PAIRS, typename R> void monoToImage(Image<R> &img, const Mono<R> &c1, const col_t col) {
    const int width = c1.width;
    const int height = c1.height;
    img.prepare(c1);
    R* background = memory.allocate<R>(height);
    const bool empty = !c1.bitmap || col < 1;
    const R mask = bitmask<R>(width);
    if (!empty) {
        R* res = memory.allocate<R>(height);
        const R* c1Bitmap = c1.bitmap;
        memcpy(res, c1Bitmap, height * sizeof(R));
        for (int y = 0; y < height; y++) {
            background[y] = mask ^ c1Bitmap[y];
        }
        img.colors = ((uint16_t)1) | (((uint16_t)1) << col);
    } else {
        for (int y = 0; y < height; y++) {
            background[y] = mask;
        }
        img.colors = 1;
    }
}

template<int PAIRS, typename R> class MonoToImageOriginalColor: public Transform1<PAIRS, Image<R>, Mono<R> >  {
public:
    virtual bool isReasonable() const {
        const Mono<R>* c1 = this->s1->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            if (c1[pair].bitmap && c1[pair].color > 0) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const col_t col = ensureCol(c1.color);
        Image<R> &img = this->r[pair];
        monoToImage<PAIRS, R>(img, c1, col);
    }

    static MonoToImageOriginalColor<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MonoToImageOriginalColor<PAIRS, R> *obj = memory.allocate<MonoToImageOriginalColor<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MonoToImageOriginalColor() {};
};

template<int PAIRS, typename R> class MonoToImage: public Transform2<PAIRS, Image<R>, Mono<R>, Col>  {
public:
    virtual bool isReasonable() const {
        const Mono<R>* c1 = this->s1->r;
        const Col* col = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            if (c1[pair].bitmap && ((col_t)col[pair]) > 0) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const col_t col = this->s2->r[pair];
        Image<R> &img = this->r[pair];
        monoToImage<PAIRS, R>(img, c1, col);
    }

    static MonoToImage<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MonoToImage<PAIRS, R> *obj = memory.allocate<MonoToImage<PAIRS, R> >();
        obj->setData(data.mono1, data.c1);
        return obj;
    }

    virtual ~MonoToImage() {};
};

template<int PAIRS, typename R> class BoundsMono: public Transform1<PAIRS, Rect, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        this->r[pair] = this->s1->r[pair].getRect();
    }

    static BoundsMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        BoundsMono<PAIRS, R> *obj = memory.allocate<BoundsMono<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~BoundsMono() {};
};

template<int PAIRS, typename R> class BoundsImage: public Transform1<PAIRS, Rect, Image<R> > {
public:
    virtual void recalc(const int pair) {
        this->r[pair] = this->s1->r[pair].getRect();
    }

    static BoundsImage<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        BoundsImage<PAIRS, R> *obj = memory.allocate<BoundsImage<PAIRS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~BoundsImage() {};
};

template<int PAIRS, typename R> class OriginalColor: public Transform1<PAIRS, Col, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].color;
    }

    static OriginalColor<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        OriginalColor<PAIRS, R> *obj = memory.allocate<OriginalColor<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~OriginalColor() {};
};

template<int PAIRS, typename R> class RectWidth: public Transform1<PAIRS, Num, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].width();
    }

    static RectWidth<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectWidth<PAIRS, R> *obj = memory.allocate<RectWidth<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectWidth() {};
};

template<int PAIRS, typename R> class RectHeight: public Transform1<PAIRS, Num, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].height();
    }

    static RectHeight<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectHeight<PAIRS, R> *obj = memory.allocate<RectHeight<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectHeight() {};
};

template<int PAIRS, typename R> class RectX1: public Transform1<PAIRS, Num, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].x1;
    }

    static RectX1<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectX1<PAIRS, R> *obj = memory.allocate<RectX1<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectX1() {};
};

template<int PAIRS, typename R> class RectY1: public Transform1<PAIRS, Num, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].y1;
    }

    static RectY1<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectY1<PAIRS, R> *obj = memory.allocate<RectY1<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectY1() {};
};

template<int PAIRS, typename R> class RectX2: public Transform1<PAIRS, Num, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].x2;
    }

    static RectX2<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectX2<PAIRS, R> *obj = memory.allocate<RectX2<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectX2() {};
};

template<int PAIRS, typename R> class RectY2: public Transform1<PAIRS, Num, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].y2;
    }

    static RectY2<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectY2<PAIRS, R> *obj = memory.allocate<RectY2<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectY2() {};
};

template<int PAIRS, typename R> class RectX2M1: public Transform1<PAIRS, Num, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].x2 - 1;
    }

    static RectX2M1<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectX2M1<PAIRS, R> *obj = memory.allocate<RectX2M1<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectX2M1() {};
};

template<int PAIRS, typename R> class RectY2M1: public Transform1<PAIRS, Num, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].y2 - 1;
    }

    static RectY2M1<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectY2M1<PAIRS, R> *obj = memory.allocate<RectY2M1<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectY2M1() {};
};

template<int PAIRS, typename R> class CornerTL: public Transform1<PAIRS, Pos, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].x = this->s1->r[pair].x1;
        this->r[pair].y = this->s1->r[pair].y1;
    }

    static CornerTL<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CornerTL<PAIRS, R> *obj = memory.allocate<CornerTL<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~CornerTL() {};
};

template<int PAIRS, typename R> class CornerTR: public Transform1<PAIRS, Pos, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].x = this->s1->r[pair].x2 - 1;
        this->r[pair].y = this->s1->r[pair].y1;
    }

    static CornerTR<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CornerTR<PAIRS, R> *obj = memory.allocate<CornerTR<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~CornerTR() {};
};

template<int PAIRS, typename R> class CornerBL: public Transform1<PAIRS, Pos, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].x = this->s1->r[pair].x1;
        this->r[pair].y = this->s1->r[pair].y2 - 1;
    }

    static CornerBL<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CornerBL<PAIRS, R> *obj = memory.allocate<CornerBL<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~CornerBL() {};
};

template<int PAIRS, typename R> class CornerBR: public Transform1<PAIRS, Pos, Rect> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].x = this->s1->r[pair].x2 - 1;
        this->r[pair].y = this->s1->r[pair].y2 - 1;
    }

    static CornerBR<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CornerBR<PAIRS, R> *obj = memory.allocate<CornerBR<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~CornerBR() {};
};

template<int PAIRS, typename R> class RectCenter: public Transform1<PAIRS, Pos, Rect> {
public:
    virtual void recalc(const int pair) {
        const Rect rect = this->s1->r[pair];
        this->r[pair].x = (rect.x1 + rect.x2) >> 1;
        this->r[pair].y = (rect.y1 + rect.y2) >> 1;
    }

    static RectCenter<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectCenter<PAIRS, R> *obj = memory.allocate<RectCenter<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectCenter() {};
};

template<int PAIRS, typename R> class Minus: public Transform2<PAIRS, Num, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v - this->s2->r[pair].v;
    }

    static Minus<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Minus<PAIRS, R> *obj = memory.allocate<Minus<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Minus() {};
};

template<int PAIRS, typename R> class Plus: public Transform2<PAIRS, Num, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v + this->s2->r[pair].v;
    }

    static Plus<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Plus<PAIRS, R> *obj = memory.allocate<Plus<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Plus() {};
};

template<int PAIRS, typename R> class Divide: public Transform2<PAIRS, Num, Num, Num> {
public:
    virtual void recalc(const int pair) {
        const num_t b = this->s2->r[pair].v;
        this->r[pair].v = b > 0 ? this->s1->r[pair].v / b : 64;
    }

    static Divide<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Divide<PAIRS, R> *obj = memory.allocate<Divide<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Divide() {};
};

template<int PAIRS, typename R> class Reminder: public Transform2<PAIRS, Num, Num, Num> {
public:
    virtual void recalc(const int pair) {
        const num_t b = this->s2->r[pair].v;
        this->r[pair].v = b > 0 ? this->s1->r[pair].v % b : 0;
    }

    static Reminder<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Reminder<PAIRS, R> *obj = memory.allocate<Reminder<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Reminder() {};
};

template<int PAIRS, typename R> class Multiply: public Transform2<PAIRS, Num, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v * this->s2->r[pair].v;
    }

    static Multiply<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Multiply<PAIRS, R> *obj = memory.allocate<Multiply<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Multiply() {};
};

template<int PAIRS, typename R> class Min: public Transform2<PAIRS, Num, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = min(this->s1->r[pair].v, this->s2->r[pair].v);
    }

    static Min<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Min<PAIRS, R> *obj = memory.allocate<Min<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Min() {};
};

template<int PAIRS, typename R> class Max: public Transform2<PAIRS, Num, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = max(this->s1->r[pair].v, this->s2->r[pair].v);
    }

    static Max<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Max<PAIRS, R> *obj = memory.allocate<Max<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Max() {};
};

template<int PAIRS, typename R> class Divisible: public Transform2<PAIRS, Bool, Num, Num> {
public:
    virtual void recalc(const int pair) {
        const num_t b = this->s2->r[pair].v;
        this->r[pair].v = b && this->s1->r[pair].v % b == 0;
    }

    static Divisible<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Divisible<PAIRS, R> *obj = memory.allocate<Divisible<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Divisible() {};
};

template<int PAIRS, typename R> class Equals: public Transform2<PAIRS, Bool, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v == this->s2->r[pair].v;
    }

    static Equals<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Equals<PAIRS, R> *obj = memory.allocate<Equals<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Equals() {};
};

template<int PAIRS, typename R> class Greater: public Transform2<PAIRS, Bool, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v > this->s2->r[pair].v;
    }

    static Greater<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Greater<PAIRS, R> *obj = memory.allocate<Greater<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Greater() {};
};

template<int PAIRS, typename R> class Smaller: public Transform2<PAIRS, Bool, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v < this->s2->r[pair].v;
    }

    static Smaller<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Smaller<PAIRS, R> *obj = memory.allocate<Smaller<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Smaller() {};
};

template<int PAIRS, typename R> class NotEquals: public Transform2<PAIRS, Bool, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v != this->s2->r[pair].v;
    }

    static NotEquals<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        NotEquals<PAIRS, R> *obj = memory.allocate<NotEquals<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~NotEquals() {};
};

template<int PAIRS, typename R> class GreaterOrEquals: public Transform2<PAIRS, Bool, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v >= this->s2->r[pair].v;
    }

    static GreaterOrEquals<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        GreaterOrEquals<PAIRS, R> *obj = memory.allocate<GreaterOrEquals<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~GreaterOrEquals() {};
};

template<int PAIRS, typename R> class SmallerOrEquals: public Transform2<PAIRS, Bool, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v <= this->s2->r[pair].v;
    }

    static SmallerOrEquals<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        SmallerOrEquals<PAIRS, R> *obj = memory.allocate<SmallerOrEquals<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~SmallerOrEquals() {};
};

template<int PAIRS, typename R> class EqualsCol: public Transform2<PAIRS, Bool, Col, Col> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v == this->s2->r[pair].v;
    }

    static EqualsCol<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        EqualsCol<PAIRS, R> *obj = memory.allocate<EqualsCol<PAIRS, R> >();
        obj->setData(data.c1, data.c2);
        return obj;
    }

    virtual ~EqualsCol() {};
};

template<int PAIRS, typename R> class NotEqualsCol: public Transform2<PAIRS, Bool, Col, Col> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v != this->s2->r[pair].v;
    }

    static NotEqualsCol<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        NotEqualsCol<PAIRS, R> *obj = memory.allocate<NotEqualsCol<PAIRS, R> >();
        obj->setData(data.c1, data.c2);
        return obj;
    }

    virtual ~NotEqualsCol() {};
};

template<int PAIRS, typename R> class Not: public Transform1<PAIRS, Bool, Bool> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = !this->s1->r[pair].v;
    }

    static Not<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Not<PAIRS, R> *obj = memory.allocate<Not<PAIRS, R> >();
        obj->setData(data.b1);
        return obj;
    }

    virtual ~Not() {};
};

template<int PAIRS, typename R> class And: public Transform2<PAIRS, Bool, Bool, Bool> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v && this->s2->r[pair].v;
    }

    static And<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        And<PAIRS, R> *obj = memory.allocate<And<PAIRS, R> >();
        obj->setData(data.b1, data.b2);
        return obj;
    }

    virtual ~And() {};
};

template<int PAIRS, typename R> class AndNot: public Transform2<PAIRS, Bool, Bool, Bool> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v && !this->s2->r[pair].v;
    }

    static AndNot<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        AndNot<PAIRS, R> *obj = memory.allocate<AndNot<PAIRS, R> >();
        obj->setData(data.b1, data.b2);
        return obj;
    }

    virtual ~AndNot() {};
};

template<int PAIRS, typename R> class Or: public Transform2<PAIRS, Bool, Bool, Bool> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v || this->s2->r[pair].v;
    }

    static Or<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Or<PAIRS, R> *obj = memory.allocate<Or<PAIRS, R> >();
        obj->setData(data.b1, data.b2);
        return obj;
    }

    virtual ~Or() {};
};

template<int PAIRS, typename R> class Xor: public Transform2<PAIRS, Bool, Bool, Bool> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v ^ this->s2->r[pair].v;
    }

    static Xor<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        Xor<PAIRS, R> *obj = memory.allocate<Xor<PAIRS, R> >();
        obj->setData(data.b1, data.b2);
        return obj;
    }

    virtual ~Xor() {};
};

template<int PAIRS, typename R> class IfElseNum: public Transform3<PAIRS, Num, Bool, Num, Num> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v ? this->s2->r[pair].v : this->s3->r[pair].v;
    }

    static IfElseNum<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        IfElseNum<PAIRS, R> *obj = memory.allocate<IfElseNum<PAIRS, R> >();
        obj->setData(data.b1, data.n1, data.n2);
        return obj;
    }

    virtual ~IfElseNum() {};
};

template<int PAIRS, typename R> class IfElseCol: public Transform3<PAIRS, Col, Bool, Col, Col> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].v ? this->s2->r[pair].v : this->s3->r[pair].v;
    }

    static IfElseCol<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        IfElseCol<PAIRS, R> *obj = memory.allocate<IfElseCol<PAIRS, R> >();
        obj->setData(data.b1, data.c1, data.c2);
        return obj;
    }

    virtual ~IfElseCol() {};
};

template<int PAIRS, typename R> class IfElseMono: public Transform3<PAIRS, Mono<R>, Bool, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        this->r[pair] = this->s1->r[pair].v ? this->s2->r[pair] : this->s3->r[pair];
    }

    static IfElseMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        IfElseMono<PAIRS, R> *obj = memory.allocate<IfElseMono<PAIRS, R> >();
        obj->setData(data.b1, data.mono1, data.mono2);
        return obj;
    }

    virtual ~IfElseMono() {};
};

template<int PAIRS, typename R> class IfElseImage: public Transform3<PAIRS, Image<R>, Bool, Image<R>, Image<R> > {
public:
    virtual void recalc(const int pair) {
        this->r[pair] = this->s1->r[pair].v ? this->s2->r[pair] : this->s3->r[pair];
    }

    static IfElseImage<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        IfElseImage<PAIRS, R> *obj = memory.allocate<IfElseImage<PAIRS, R> >();
        obj->setData(data.b1, data.img1, data.img2);
        return obj;
    }

    virtual ~IfElseImage() {};
};



template<int PAIRS, typename R> class DivideBase: public Transform3<PAIRS, Num, Num, Num, Num> {
public:
    virtual bool isReasonable() const {
        for (int pair = 0; pair < PAIRS; pair++) {
            const num_t a = this->s2->r[pair].v;
            const num_t b = this->s3->r[pair].v;
            if (a <= 0 || b < 0 || b >= a) {
                return false;
            }
        }
        return true;
    }
};

template<int PAIRS, typename R> class DivideW: public Transform3<PAIRS, Rect, Rect, Num, Num> {
public:
    virtual bool isReasonable() const {
        for (int pair = 0; pair < PAIRS; pair++) {
            const num_t width = this->s1->r[pair].width();
            const num_t a = this->s2->r[pair].v;
            const num_t b = this->s3->r[pair].v;
            if (a <= 0 || b < 0 || b >= a || a + a >= width + 1 || (width % a != 0 && (width - 1) % a != 0 && (width + 1) % a != 0)) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int pair) {
        const Rect rect = this->s1->r[pair];
        const num_t a = this->s2->r[pair].v;
        const num_t b = this->s3->r[pair].v;
        Rect &res = this->r[pair];
        if (a <= 0 || b < 0 || b >= a) {
            res = rect;
        } else {
            const num_t width = rect.width();
            const num_t rem = width % a;
            if (rem == a - 1) {
                const num_t div = (width + 1) / a;
                res.x1 = rect.x1 + div * b;
                res.y1 = rect.y1;
                res.x2 = rect.x1 + div * (b + 1) - (div > 0);
                res.y2 = rect.y2;
            } else if (rem == 1) {
                const num_t div = (width - 1) / a;
                res.x1 = rect.x1 + div * b + (div > 0);
                res.y1 = rect.y1;
                res.x2 = rect.x1 + div * (b + 1);
                res.y2 = rect.y2;
            } else {
                const num_t div = width / a;
                res.x1 = rect.x1 + div * b;
                res.y1 = rect.y1;
                res.x2 = rect.x1 + div * (b + 1);
                res.y2 = rect.y2;
            }
        }
    }

    static DivideW<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        DivideW<PAIRS, R> *obj = memory.allocate<DivideW<PAIRS, R> >();
        obj->setData(data.r1, data.n1, data.n2);
        return obj;
    }

    virtual ~DivideW() {};
};

template<int PAIRS, typename R> class DivideH: public Transform3<PAIRS, Rect, Rect, Num, Num> {
public:
    virtual bool isReasonable() const {
        for (int pair = 0; pair < PAIRS; pair++) {
            const num_t height = this->s1->r[pair].height();
            const num_t a = this->s2->r[pair].v;
            const num_t b = this->s3->r[pair].v;
            if (a <= 0 || b < 0 || b >= a || a + a >= height + 1 || (height % a != 0 && (height - 1) % a != 0 && (height + 1) % a != 0)) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int pair) {
        const Rect rect = this->s1->r[pair];
        const num_t a = this->s2->r[pair].v;
        const num_t b = this->s3->r[pair].v;
        Rect &res = this->r[pair];
        if (a <= 0 || b < 0 || b >= a) {
            res = rect;
        } else {
            const num_t height = rect.height();
            const num_t rem = height % a;
            if (rem == a - 1) {
                const num_t div = (height + 1) / a;
                res.x1 = rect.x1;
                res.y1 = rect.y1 + div * b;
                res.x2 = rect.x2;
                res.y2 = rect.y1 + div * (b + 1) - (div > 0);
            } else if (rem == 1) {
                const num_t div = (height - 1) / a;
                res.x1 = rect.x1;
                res.y1 = rect.y1 + div * b + (div > 0);
                res.x2 = rect.x2;
                res.y2 = rect.y1 + div * (b + 1);
            } else {
                const num_t div = height / a;
                res.x1 = rect.x1;
                res.y1 = rect.y1 + div * b;
                res.x2 = rect.x2;
                res.y2 = rect.y1 + div * (b + 1);
            }
        }
    }

    static DivideH<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        DivideH<PAIRS, R> *obj = memory.allocate<DivideH<PAIRS, R> >();
        obj->setData(data.r1, data.n1, data.n2);
        return obj;
    }

    virtual ~DivideH() {};
};

template<int PAIRS, typename R> class PosXY: public Transform2<PAIRS, Pos, Num, Num> {
public:
    virtual bool isReasonable() const {
        for (int pair = 0; pair < PAIRS; pair++) {
            if (this->s1->r[pair].v < 0 || this->s2->r[pair].v < 0) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int pair) {
        this->r[pair].x = this->s1->r[pair].v;
        this->r[pair].y = this->s2->r[pair].v;
    }

    static PosXY<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PosXY<PAIRS, R> *obj = memory.allocate<PosXY<PAIRS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~PosXY() {};
};

template<int PAIRS, typename R> class PosX: public Transform1<PAIRS, Num, Pos> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].x;
    }

    static PosX<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PosX<PAIRS, R> *obj = memory.allocate<PosX<PAIRS, R> >();
        obj->setData(data.p1);
        return obj;
    }

    virtual ~PosX() {};
};

template<int PAIRS, typename R> class PosY: public Transform1<PAIRS, Num, Pos> {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].y;
    }

    static PosY<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PosY<PAIRS, R> *obj = memory.allocate<PosY<PAIRS, R> >();
        obj->setData(data.p1);
        return obj;
    }

    virtual ~PosY() {};
};

template<int PAIRS, typename R> class RectPosPos: public Transform2<PAIRS, Rect, Pos, Pos> {
public:
    virtual void recalc(const int pair) {
        Rect &res = this->r[pair];
        const num_t x1 = this->s1->r[pair].x;
        const num_t y1 = this->s1->r[pair].y;
        const num_t x2 = this->s2->r[pair].x;
        const num_t y2 = this->s2->r[pair].y;
        res.x1 = min(x1, x2);
        res.y1 = min(y1, y2);
        res.x2 = max(x1, x2) + 1;
        res.y2 = max(y1, y2) + 1;
    }

    static RectPosPos<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectPosPos<PAIRS, R> *obj = memory.allocate<RectPosPos<PAIRS, R> >();
        obj->setData(data.p1, data.p2);
        return obj;
    }

    virtual ~RectPosPos() {};
};

template<int PAIRS, typename R> class EnlargeRectByOne: public Transform1<PAIRS, Rect, Rect> {
public:
    virtual void recalc(const int pair) {
        const Rect r1 = this->s1->r[pair];
        Rect &res = this->r[pair];
        res.x1 = r1.x1 - 1;
        res.y1 = r1.y1 - 1;
        res.x2 = r1.x2 + 1;
        res.y2 = r1.y2 + 1;
    }

    static EnlargeRectByOne<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        EnlargeRectByOne<PAIRS, R> *obj = memory.allocate<EnlargeRectByOne<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~EnlargeRectByOne() {};
};

template<int PAIRS, typename R> class ShrinkRectByOne: public Transform1<PAIRS, Rect, Rect> {
public:
    virtual void recalc(const int pair) {
        const Rect r1 = this->s1->r[pair];
        Rect &res = this->r[pair];
        res.x1 = r1.x1 + 1;
        res.y1 = r1.y1 + 1;
        res.x2 = max((int)res.x1, r1.x2 - 1);
        res.y2 = max((int)res.y1, r1.y2 - 1);
    }

    static ShrinkRectByOne<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        ShrinkRectByOne<PAIRS, R> *obj = memory.allocate<ShrinkRectByOne<PAIRS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~ShrinkRectByOne() {};
};

template<int PAIRS, typename R> class MostPopularColor: public Transform1<PAIRS, Col, Image<R> > {
public:
    uint16_t constColors;

    MostPopularColor(): constColors(1) {
    }

    virtual void recalc(const int pair) {
        const Image<R> *img = &this->s1->r[pair];
        col_t cols[3];
        img->getPopularColors(cols, constColors);
        this->r[pair].v = cols[0];
    }

    static MostPopularColor<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MostPopularColor<PAIRS, R> *obj = memory.allocate<MostPopularColor<PAIRS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~MostPopularColor() {};
};

template<int PAIRS, typename R> class SecondPopularColor: public Transform1<PAIRS, Col, Image<R> > {
public:
    uint16_t constColors;

    SecondPopularColor(): constColors(1) {
    }

    virtual void recalc(const int pair) {
        const Image<R> *img = &this->s1->r[pair];
        col_t cols[3];
        img->getPopularColors(cols, constColors);
        this->r[pair].v = cols[1];
    }

    static SecondPopularColor<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        SecondPopularColor<PAIRS, R> *obj = memory.allocate<SecondPopularColor<PAIRS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~SecondPopularColor() {};
};

template<int PAIRS, typename R> class ThirdPopularColor: public Transform1<PAIRS, Col, Image<R> > {
public:
    uint16_t constColors;

    ThirdPopularColor(): constColors(1) {
    }

    virtual void recalc(const int pair) {
        const Image<R> *img = &this->s1->r[pair];
        col_t cols[3];
        img->getPopularColors(cols, constColors);
        this->r[pair].v = cols[2];
    }

    static ThirdPopularColor<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        ThirdPopularColor<PAIRS, R> *obj = memory.allocate<ThirdPopularColor<PAIRS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~ThirdPopularColor() {};
};

template<int PAIRS, typename R> class JoinHorizontal: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            for (int y = 0; y < height; y++) {
                const R org = c1Bitmap[y];
                if (org != (R)0) {
                    const R low = (org ^ (org - 1)) >> 1;
                    R high = (R)1;
                    while (high <= org && high) {
                        high <<= 1;
                    }
                    res[y] = (high - 1) ^ low;
                } else {
                    res[y] = 0;
                }
            }
        }
    }

    static JoinHorizontal<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        JoinHorizontal<PAIRS, R> *obj = memory.allocate<JoinHorizontal<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~JoinHorizontal() {};
};

template<int PAIRS, typename R> class JoinVertical: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1);
            R mask = 0;
            for (int y = 0; y < height; y++) {
                R org = c1Bitmap[y];
                mask |= org;
                res[y] = mask;
            }
            mask = 0;
            for (int y = height - 1; y >= 0; y--) {
                R org = c1Bitmap[y];
                mask |= org;
                res[y] &= mask;
            }
        }
    }

    static JoinVertical<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        JoinVertical<PAIRS, R> *obj = memory.allocate<JoinVertical<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~JoinVertical() {};
};

template<int PAIRS, typename R> class JoinHorizontal2: public Transform2<PAIRS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const int width = max(c1.width, c2.width);
        const int height = min(c1.height, c2.height);
        const R* c1Bitmap = c1.bitmap;
        const R* c2Bitmap = c2.bitmap;
        if (!c1Bitmap || !c2Bitmap) {
            this->r[pair].prepareEmpty(width, height, c1.color > 0 ? c1.color : c2.color);
        } else {
            R *res = this->r[pair].prepare(width, height, c1.color > 0 ? c1.color : c2.color);
            for (int y = 0; y < height; y++) {
                const R row1 = c1Bitmap[y];
                const R row2 = c2Bitmap[y];
                R row = 0;
                if (row1 != (R)0 && row2 != (R)0) {
                    R line = 0;
                    char state = '0';
                    R mask = 1;
                    for (int x = 0; x < width; x++) {
                        bool pix1 = (row1 & mask) != R(0);
                        bool pix2 = (row2 & mask) != R(0);
                        switch(state) {
                            case '0':
                                if (pix1 != pix2) {
                                    state = (pix1 ? '1' : '2');
                                }
                                break;
                            case '1':
                                if (pix1) {
                                    line = 0;
                                } else if (pix2) {
                                    row |= line;
                                    line = 0;
                                    state = '2';
                                } else {
                                    line |= mask;
                                }
                                break;
                            case '2':
                                if (pix2) {
                                    line = 0;
                                } else if (pix1) {
                                    row |= line;
                                    line = 0;
                                    state = '1';
                                } else {
                                    line |= mask;
                                }
                                break;
                        }
                        mask <<= 1;
                    }
                }
                res[y] = row;
            }
        }
    }

    static JoinHorizontal2<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        JoinHorizontal2<PAIRS, R> *obj = memory.allocate<JoinHorizontal2<PAIRS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~JoinHorizontal2() {};
};

template<int PAIRS, typename R> class JoinVertical2: public Transform2<PAIRS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const int width = max(c1.width, c2.width);
        const int height = max(c1.height, c2.height);
        const R* c1Bitmap = c1.bitmap;
        const R* c2Bitmap = c2.bitmap;
        if (!c1Bitmap || !c2Bitmap) {
            this->r[pair].prepareEmpty(width, height, c1.color > 0 ? c1.color : c2.color);
        } else {
            R *res = this->r[pair].prepare(width, height, c1.color > 0 ? c1.color : c2.color);
            R state1 = 0;
            R state2 = 0;
            R remove[height];
            memset(remove, 0, sizeof(remove[0]) * height);
            const R bmask = bitmask<R>(width);
            for (int y = 0; y < height; y++) {
                const R pix1 = c1Bitmap[y];
                const R pix2 = c2Bitmap[y];
                const R state0 = bmask &~ (state1 | state2);
                const R change0To1 = state0 & pix1 & ~pix2;
                const R change0To2 = state0 & pix2 & ~pix1;
                const R removeLine1 = state1 & pix1;
                const R change1To2AndDrawLine = state1 & ~pix1 & pix2;
                const R extendLine1 = state1 & ~pix1 & ~pix2;
                const R removeLine2 = state2 & pix2;
                const R change2To1AndDrawLine = state2 & ~pix2 & pix1;
                const R extendLine2 = state2 & ~pix2 & ~pix1;

                res[y] = extendLine1 | extendLine2;
                remove[y] = removeLine1 | removeLine2;

                state1 = (state1 | change0To1 | change2To1AndDrawLine) &~ change1To2AndDrawLine;
                state2 = (state2 | change0To2 | change1To2AndDrawLine) &~ change2To1AndDrawLine;
            }
            R removing = bmask;
            //cout << "temp" << endl;
            //printBitmap<R>(res, width, height);
            //cout << "remove" << endl;
            //printBitmap<R>(remove, width, height);
            for (int y = height - 1; y >= 0; y--) {
                removing = removing & res[y] | remove[y];
                res[y] &=~ removing;
            }
        }
    }

    static JoinVertical2<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        JoinVertical2<PAIRS, R> *obj = memory.allocate<JoinVertical2<PAIRS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~JoinVertical2() {};
};

template<int PAIRS, typename R> class LineHorizontal: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R mask = bitmask<R>(c1.width);
            R *res = this->r[pair].prepare(c1);
            for (int y = 0; y < height; y++) {
                const R org = c1Bitmap[y];
                if (org != (R)0) {
                    res[y] = mask;
                } else {
                    res[y] = 0;
                }
            }
        }
    }

    static LineHorizontal<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        LineHorizontal<PAIRS, R> *obj = memory.allocate<LineHorizontal<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~LineHorizontal() {};
};

template<int PAIRS, typename R> class LineVertical: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R mask = 0;
            for (int y = 0; y < height; y++) {
                mask |= c1Bitmap[y];
            }
            R *res = this->r[pair].prepare(c1);
            for (int y = 0; y < height; y++) {
                res[y] = mask;
            }
        }
    }

    static LineVertical<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        LineVertical<PAIRS, R> *obj = memory.allocate<LineVertical<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~LineVertical() {};
};


template<typename R> void flood2(R* res, const R* c1Bitmap, const int width, const int height, int startD, int startU, bool corners) {
    const R bmask = bitmask<R>(width);
    while(startD >= 0 || startU >= 0) {
        if (startD >= 0) {
            R mask = 0;
            for (int y = startD; y < height; y++) {
                mask |= res[y];
                R org = bmask & ~c1Bitmap[y];
                mask &= org;
                while (true) {
                    R nmask = (mask | (mask << 1)) & org;
                    if (nmask == mask) {
                        break;
                    }
                    mask = nmask;
                }
                while (true) {
                    R nmask = (mask | (mask >> 1)) & org;
                    if (nmask == mask) {
                        break;
                    }
                    mask = nmask;
                }
                if (res[y] != mask && y > startU) {
                    startU = y;
                    res[y] = mask;
                }
                if (corners) {
                    mask = mask | (mask << 1) | (mask >> 1);
                }
            }
        }
        startD = -1;
        if (startU >= 0) {
            R mask = 0;
            for (int y = startU; y >= 0; y--) {
                mask |= res[y];
                R org = bmask & ~c1Bitmap[y];
                mask &= org;
                while (true) {
                    R nmask = (mask | (mask << 1)) & org;
                    if (nmask == mask) {
                        break;
                    }
                    mask = nmask;
                }
                while (true) {
                    R nmask = (mask | (mask >> 1)) & org;
                    if (nmask == mask) {
                        break;
                    }
                    mask = nmask;
                }
                if (res[y] != mask) {
                    startD = y;
                    res[y] = mask;
                }
                if (corners) {
                    mask = mask | (mask << 1) | (mask >> 1);
                }
            }
        }
        startU = -1;
    }
}

template<typename R> void flood(R* res, const R* c1Bitmap, const int width, const int height, const int x, const int y, bool corners) {
    memset(res, 0, height * sizeof(R));
    if (y < 0 || y >= height) {
        return;
    }
    res[y] = ((R)1) << x;
    flood2<R>(res, c1Bitmap, width, height, y, y, corners);
}

template<typename R> void floodBorder(R* res, const R* c1Bitmap, const int width, const int height, bool corners) {
    memset(res, 0, height * sizeof(R));
    if (!width || !height) {
        return;
    }
    const int height1 = height - 1;
    res[0] = res[height1] = bitmask<R>(width);
    R mask = (((R)1) << (width - 1)) | (R)1;
    for (int y = 1; y < height1; y++) {
        res[y] = mask;
    }
    flood2<R>(res, c1Bitmap, width, height, 0, height1, corners);
}


template<int PAIRS, typename R> class FloodFillPos: public Transform2<PAIRS, Mono<R>, Mono<R>, Pos> {
public:
    virtual bool isReasonable() const {
        const Mono<R>* c1 = this->s1->r;
        const Pos* c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            if (c2[pair].x < 0 || c2[pair].x >= c1[pair].width || c2[pair].y < 0 || c2[pair].y >= c1[pair].height) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Pos c2 = this->s2->r[pair];
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            c1Bitmap = zeroMask<R>();
        }

        R *res = this->r[pair].prepare(c1);
        flood<R>(res, c1Bitmap, c1.width, c1.height, c2.x, c2.y, false);
    }

    static FloodFillPos<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FloodFillPos<PAIRS, R> *obj = memory.allocate<FloodFillPos<PAIRS, R> >();
        obj->setData(data.mono1, data.p1);
        return obj;
    }

    virtual ~FloodFillPos() {};
};

template<int PAIRS, typename R> class FloodFillBorder: public Transform1<PAIRS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            c1Bitmap = zeroMask<R>();
        }

        R *res = this->r[pair].prepare(c1);
        floodBorder<R>(res, c1Bitmap, c1.width, c1.height, false);
    }

    static FloodFillBorder<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FloodFillBorder<PAIRS, R> *obj = memory.allocate<FloodFillBorder<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FloodFillBorder() {};
};

template<int PAIRS, typename R> class FloodFillWhite: public Transform2<PAIRS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<PAIRS, Mono<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const int width = c1.width;
        const int height = c1.height;
        const R* c2Bitmap = c2.bitmap;
        if (width != c2.width || height != c2.height || !width || !height || !c2Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            const R* c1Bitmap = c1.bitmap;
            if (!c1Bitmap) {
                c1Bitmap = zeroMask<R>();
            }

            R *res = this->r[pair].prepare(c1);
            memcpy(res, c2Bitmap, height * sizeof(R));
            flood2<R>(res, c1Bitmap, width, height, 0, height - 1, false);
        }
    }

    static FloodFillWhite<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FloodFillWhite<PAIRS, R> *obj = memory.allocate<FloodFillWhite<PAIRS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~FloodFillWhite() {};
};

template<int PAIRS, typename R> class StampMono: public Transform2<PAIRS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        const Mono<R>* c1 = this->s1->r;
        const Mono<R>* c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            const int c1Width = c1[pair].width;
            const int c1Height = c1[pair].height;
            const int c2Width = c2[pair].width;
            const int c2Height = c2[pair].height;
            const int area2 = c2Width * c2Height;
            if (c1Width < c2Width || c1Height < c2Height ||
                area2 < 2 ||
                !c1[pair].bitmap || !c2[pair].bitmap) {
                return false;
            }
            const int cnt = countWhite<R>(c1[pair].bitmap, c1Height);
            if (cnt < 1 || cnt > 10 || cnt * area2 > c1Width * c1Height) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const int c1Width = c1.width;
        const int c1Height = c1.height;
        const int c2Width = c2.width;
        const int c2Height = c2.height;
        const R* c1Bitmap = c1.bitmap;
        const R* c2Bitmap = c2.bitmap;
        if (!c1Width || !c1Height || !c1Bitmap || !c2Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(c1Width, c1Height, (c1.color <= 0 ? c2.color : c1.color));
            memset(res, 0, c1Height * sizeof(R));
            const int c2Width2 = c2Width >> 1;
            const int c2Height2 = c2Height >> 1;
            const R bmask = bitmask<R>(c1Width);
            for (int y = 0; y < c1Height; y++) {
                R row = c1Bitmap[y];
                if (row != (R)0) {
                    R mask = 1;
                    const int maxX = c1Width - c2Width2;
                    const int y1 = y - c2Height2;
                    for(int x = c2Width2; x > 0; x--) {
                        if ((row & mask) != (R)0) {
                            for (int i = 0; i < c2Height; i++) {
                                const int y2 = y1 + i;
                                if (y2 >= 0 && y2 < c1Height) {
                                    res[y2] |= (c2Bitmap[i] >> x);
                                }
                            }
                            /*const int maxI = min(c1Height, y - c2Height2 + c2Height);
                            for (int i = max(0, y - c2Height2); i < maxI; i++) {
                                res[y + i] |= (c2Bitmap[i] >> x);
                            }*/
                        }
                        mask <<= 1;
                    }
                    for(int x = 0; x < maxX; x++) {
                        if ((row & mask) != (R)0) {
                            for (int i = 0; i < c2Height; i++) {
                                const int y2 = y1 + i;
                                if (y2 >= 0 && y2 < c1Height) {
                                    res[y2] |= ((c2Bitmap[i] << x) & bmask);
                                }
                            }
                            /*const int maxI = min(c1Height - y, y - c2Height2 + c2Height);
                            for (int i = max(0, c2Height2 - y); i < maxI; i++) {
                                res[y + i] |= ((c2Bitmap[i] << x) & bmask);
                            }*/
                        }
                        mask <<= 1;
                    }
                }
            }
            for (int y = 0; y < c1Height; y++) {
                res[y] &= bmask;
            }
        }
    }

    static StampMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        StampMono<PAIRS, R> *obj = memory.allocate<StampMono<PAIRS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~StampMono() {};
};

template<int PAIRS, typename R> class FractalMonoMono: public Transform2<PAIRS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        const Mono<R>* c1 = this->s1->r;
        const Mono<R>* c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            const int c1Width = c1[pair].width;
            const int c1Height = c1[pair].height;
            const int c2Width = c2[pair].width;
            const int c2Height = c2[pair].height;
            const int width = c1Width * c2Width;
            const int height = c1Height * c2Height;
            if (width < 1 || width > (sizeof(R) << 3) ||
                height < 1 || height > (sizeof(R) << 3) ||
                !c1[pair].bitmap || !c2[pair].bitmap) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const int c1Width = c1.width;
        const int c1Height = c1.height;
        const int c2Width = c2.width;
        const int c2Height = c2.height;
        const int width = c1Width * c2Width;
        const int height = c1Height * c2Height;
        const R* c1Bitmap = c1.bitmap;
        const R* c2Bitmap = c2.bitmap;
        if (!width || !height ||
            width > (sizeof(R) << 3) ||
            height > (sizeof(R) << 3) ||
            !c1Bitmap || !c2Bitmap) {
            this->r[pair].prepareEmpty(c1);
        } else {
            R *res = this->r[pair].prepare(width, height, (c1.color <= 0 ? c2.color : c1.color));
            memset(res, 0, height * sizeof(R));
            int y = 0;
            for (int y1 = 0; y1 < c1Height; y1++) {
                R row = c1Bitmap[y1];
                int x = 0;
                while (row != (R)0) {
                    if (row & 1) {
                        for (int i = 0; i < c2Height; i++) {
                            res[y + i] |= (c2Bitmap[i] << x);
                        }
                    }
                    x += c2Width;
                    row >>= 1;
                }
                y += c2Height;
            }
        }
    }

    static FractalMonoMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FractalMonoMono<PAIRS, R> *obj = memory.allocate<FractalMonoMono<PAIRS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~FractalMonoMono() {};
};

template<int PAIRS, typename R> class FractalImageMono: public Transform2<PAIRS, Image<R>, Image<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        static const int max = (sizeof(R) << 3);
        const Image<R>* c1 = this->s1->r;
        const Mono<R>* c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            const int c1Width = c1->width;
            const int c1Height = c1->height;
            const int c2Width = c2->width;
            const int c2Height = c2->height;
            const int width = c1Width * c2Width;
            const int height = c1Height * c2Height;
            if (width < 1 || width > max ||
                height < 1 || height > max ||
                !c2->bitmap) {
                return false;
            }
            c1++;
            c2++;
        }
        return true;
    }

    virtual void recalc(const int pair) {
        const Image<R> &c1 = this->s1->r[pair];
        const Mono<R> &c2 = this->s2->r[pair];
        const int c1Width = c1.width;
        const int c1Height = c1.height;
        const int c2Width = c2.width;
        const int c2Height = c2.height;
        const int width = c1Width * c2Width;
        const int height = c1Height * c2Height;
        const R* c2Bitmap = c2.bitmap;
        if (!width || !height ||
            width > (sizeof(R) << 3) ||
            height > (sizeof(R) << 3) ||
            !c2Bitmap) {
            this->r[pair].prepare(0, 0);
        } else {
            this->r[pair].prepare(width, height);
            memory.allocate<R>(height);
            forColors(&c1) {
                if (!currentColor) {
                    continue;
                }
                R* res = memory.allocate<R>(height);
                memset(res, 0, height * sizeof(R));
                int y = 0;
                for (int y1 = 0; y1 < c1Height; y1++) {
                    R row = bitmap[y1];
                    int x = 0;
                    while (row != (R)0) {
                        if (row & 1) {
                            for (int i = 0; i < c2Height; i++) {
                                res[y + i] |= (c2Bitmap[i] << x);
                            }
                        }
                        x += c2Width;
                        row >>= 1;
                    }
                    y += c2Height;
                }
            }
            this->r[pair].colors = c1.colors | 1;
            this->r[pair].createBackground();
        }
    }

    static FractalImageMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FractalImageMono<PAIRS, R> *obj = memory.allocate<FractalImageMono<PAIRS, R> >();
        obj->setData(data.img1, data.mono2);
        return obj;
    }

    virtual ~FractalImageMono() {};
};

template<int PAIRS, typename R> class CropMono: public Transform2<PAIRS, Mono<R>, Mono<R>, Rect> {
public:
    virtual bool isReasonable() const {
        if (dynamic_cast<CropMono<PAIRS, R>*>(this->s1)) {
            return false;
        }

        const Mono<R>* c1 = this->s1->r;
        const Rect* c2 = this->s2->r;
        for (int pair = 0; pair < PAIRS; pair++) {
            const Rect rect = intersection(c1[pair].getRect2(), c2[pair]);
            if (rect.isEmpty()) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int pair) {
        const Mono<R> &c1 = this->s1->r[pair];
        const Rect &c2 = this->s2->r[pair];
        const Rect rect = intersection(c1.getRect2(), c2);

        const int width = rect.width();
        const int height = rect.height();
        if (rect.isEmpty() || !c1.bitmap) {
            this->r[pair].prepareEmpty(0, 0, c1.color);
        } else {
            const R* c1Bitmap = c1.bitmap + rect.y1;
            const R mask = bitmask<R>(width);
            R* res = this->r[pair].prepare(width, height, c1.color);
            for (int y = 0; y < height; y++) {
                res[y] = (c1Bitmap[y] >> rect.x1) & mask;
            }
        }
    }

    static CropMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CropMono<PAIRS, R> *obj = memory.allocate<CropMono<PAIRS, R> >();
        obj->setData(data.mono1, data.r1);
        return obj;
    }

    virtual ~CropMono() {};
};

template<int PAIRS, typename R> class FindRectsMono: public Transform1<PAIRS, RectList, Mono<R> > {
public:
    virtual void recalc(const int pair) {
        RectList& res = this->r[pair];
        res.prepare();
        const Mono<R> &mono = this->s1->r[pair];
        const int width = mono.height;
        const int height = mono.height;
        const R* bitmap = mono.bitmap;
        if (!bitmap) {
            return;
        }
        for (int y = 0; y < height; y++) {
            R row = bitmap[y];
            for (int x = 0; x < width; x++) {
                if (((row >> x) & (R)1) != (R)0) {
                    int x1 = x;
                    int y1 = y;
                    int x2 = x1 + 1;
                    while (x2 < width && ((row >> x2) & (R)1) != (R)0) {
                        x2++;
                    }
                    /*if (x2 - x1 <= 1) {
                        x = x2;
                        continue;
                    }*/
                    const R mask = (((R)1) << x1) | (((R)1) << (x2 - 1));
                    if (y1 > 0 && (bitmap[y1 - 1] & mask) != (R)0) {
                        x = x2;
                        continue;
                    }
                    int y2 = y1 + 1;
                    while (y2 < height && (bitmap[y2] & mask) == mask) {
                        y2++;
                    }
                    const R range = rangeMask<R>(x1, x2);
                    if (/*y2 - y1 <= 1 || */(bitmap[y2 - 1] & range) != range) {
                        x = x2;
                        continue;
                    }
                    Rect *rect = res.newItem();
                    rect->x1 = x1;
                    rect->y1 = y1;
                    rect->x2 = x2;
                    rect->y2 = y2;
                    x = x2;
                }
            }
        }
    }

    static FindRectsMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FindRectsMono<PAIRS, R> *obj = memory.allocate<FindRectsMono<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindRectsMono() {};
};

template<int PAIRS, typename R> class FindShapesMono: public Transform1<PAIRS, MonoList<R>, Mono<R> > {
    bool corners;

public:
    FindShapesMono(bool corners = true) {
        this->corners = corners;
    }

    virtual void recalc(const int pair) {
        const Mono<R> &mono = this->s1->r[pair];
        const R* bitmap = mono.bitmap;
        MonoList<R>& res = this->r[pair];
        res.prepare();
        if (!bitmap) {
            return;
        }
        const int width = mono.width;
        const int height = mono.height;
        const col_t color = mono.color;
        const R mask = bitmask<R>(width);

        R used[height];
        notMask<R>(used, bitmap, width, height);

        for (int y = 0; y < height; y++) {
            int x = 0;
            while (used[y] != mask && x < width) {
                // cout << "x=" << x << " y=" <<y << " width=" << width << " height=" << height << " used[y]=" << (int)used[y] << " size=" << res.size << endl;
                //printBitmap(used, width, height);
                if ((used[y] & (((R)1) << x)) == 0) {
                    // cout << "fill " << x << endl;
                    R figure[height];
                    flood<R>(figure, used, width, height, x, y, corners);

                    MonoRect<R> *monoRect = res.newItem();
                    monoRect->rect = trimBlack(monoRect->mono, figure, height, color);

                    orMask<R>(used, used, figure, height, height);
                }
                x++;
            }
        }
    }

    static FindShapesMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FindShapesMono<PAIRS, R> *obj = memory.allocate<FindShapesMono<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindShapesMono() {};
};

template<int PAIRS, typename R> class FindShapesMono2: public FindShapesMono<PAIRS, R> {
public:
    FindShapesMono2():
        FindShapesMono<PAIRS, R>(false) {
    }

    static FindShapesMono2<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        FindShapesMono2<PAIRS, R> *obj = memory.allocate<FindShapesMono2<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindShapesMono2() {};
};

template<int PAIRS, typename R> class ColorsAsMonoList: public Transform1<PAIRS, MonoList<R>, Image<R> > {
public:
    virtual void recalc(const int pair) {
        const Image<R> &img = this->s1->r[pair];
        const int width = img.width;
        const int height = img.height;
        MonoList<R>& res = this->r[pair];
        res.prepare();
        forColors(&img) {
            col_t cur = currentColor;
            if (cur > 0) {
                MonoRect<R> * monoRect = res.newItem();
                monoRect->rect = trimBlack(monoRect->mono, bitmap, height, cur);
            }
        }
    }

    static ColorsAsMonoList<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        ColorsAsMonoList<PAIRS, R> *obj = memory.allocate<ColorsAsMonoList<PAIRS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~ColorsAsMonoList() {};
};

template<int PAIRS, class T, class T2, class L> class PickFromList: public Transform1<PAIRS, T, L> {
    virtual void recalc(const int pair) {
        ListItem<T2>* item = this->s1->r[pair].list;
        T2 *res = NULL;
        int score = 1 << (sizeof(int) * 8 - 1); // INT_MIN
        for(int i = 0; item && i < MAX_LIST_LENGTH; i++) {
            int sc = calcScore(item->val);
            if (sc > score) {
                res = &item->val;
                score = sc;
            }
            item = item->next;
        }
        if (res != NULL) {
            this->r[pair] = *res;
        } else {
            this->r[pair] = T::empty();
        }
    }

    virtual int calcScore(const T2& item) const=0;
};

template<int PAIRS, typename R> class MonoListSize: public Transform1<PAIRS, Num, MonoList<R> > {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].size;
    }

    static MonoListSize<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MonoListSize<PAIRS, R> *obj = memory.allocate<MonoListSize<PAIRS, R> >();
        obj->setData(data.monoList);
        return obj;
    }

    virtual ~MonoListSize() {};
};

template<int PAIRS, typename R> class PickLargestMono: public PickFromList<PAIRS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return item.rect.area();
    }

    static PickLargestMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickLargestMono<PAIRS, R> *obj = memory.allocate<PickLargestMono<PAIRS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickSmallestMono: public PickFromList<PAIRS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return -item.rect.area();
    }

    static PickSmallestMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickSmallestMono<PAIRS, R> *obj = memory.allocate<PickSmallestMono<PAIRS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickWhitestMono: public PickFromList<PAIRS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return countWhite<R>(item.mono.bitmap, item.mono.height);
    }

    static PickWhitestMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickWhitestMono<PAIRS, R> *obj = memory.allocate<PickWhitestMono<PAIRS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickLeftMono: public PickFromList<PAIRS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        int score = ((255 - (int)item.rect.x1) << 8) - item.rect.y1;
        return score;
    }

    static PickLeftMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickLeftMono<PAIRS, R> *obj = memory.allocate<PickLeftMono<PAIRS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickRightMono: public PickFromList<PAIRS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return (((int)item.rect.x2) << 8) + item.rect.y1;
    }

    static PickRightMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickRightMono<PAIRS, R> *obj = memory.allocate<PickRightMono<PAIRS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickTopMono: public PickFromList<PAIRS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return ((255 - (int)item.rect.y1) << 8) - item.rect.x1;
    }

    static PickTopMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickTopMono<PAIRS, R> *obj = memory.allocate<PickTopMono<PAIRS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickBottomMono: public PickFromList<PAIRS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return (((int)item.rect.y2) << 8) + item.rect.x1;
    }

    static PickBottomMono<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickBottomMono<PAIRS, R> *obj = memory.allocate<PickBottomMono<PAIRS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int PAIRS, typename R> class MonoListToRectList: public Transform1<PAIRS, RectList, MonoList<R> > {
public:
    virtual void recalc(const int pair) {
        const MonoList<R> &monoList = this->s1->r[pair];
        RectList& rectList = this->r[pair];
        rectList.prepare();
        ListItem<MonoRect<R> >* item = this->s1->r[pair].list;
        for(int i = 0; item && i < MAX_LIST_LENGTH; i++) {
            Rect *rect = rectList.newItem();
            *rect = item->val.rect;
            item = item->next;
        }
    }

    static MonoListToRectList<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        MonoListToRectList<PAIRS, R> *obj = memory.allocate<MonoListToRectList<PAIRS, R> >();
        obj->setData(data.monoList);
        return obj;
    }

    virtual ~MonoListToRectList() {};
};

template<int PAIRS, typename R> class RectListSize: public Transform1<PAIRS, Num, RectList > {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = this->s1->r[pair].size;
    }

    static RectListSize<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        RectListSize<PAIRS, R> *obj = memory.allocate<RectListSize<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }

    virtual ~RectListSize() {};
};

template<int PAIRS, typename R> class PickLargestRect: public PickFromList<PAIRS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& item) const {
        return item.area();
    }

    static PickLargestRect<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickLargestRect<PAIRS, R> *obj = memory.allocate<PickLargestRect<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickSmallestRect: public PickFromList<PAIRS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& item) const {
        return -item.area();
    }

    static PickSmallestRect<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickSmallestRect<PAIRS, R> *obj = memory.allocate<PickSmallestRect<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickLeftRect: public PickFromList<PAIRS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& rect) const {
        return ((255 - (int)rect.x1) << 8) - rect.y1;
    }

    static PickLeftRect<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickLeftRect<PAIRS, R> *obj = memory.allocate<PickLeftRect<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickRightRect: public PickFromList<PAIRS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& rect) const {
        return (((int)rect.x2) << 8) + rect.y1;
    }

    static PickRightRect<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickRightRect<PAIRS, R> *obj = memory.allocate<PickRightRect<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickTopRect: public PickFromList<PAIRS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& rect) const {
        return ((255 - (int)rect.y1) << 8) - rect.x1;
    }

    static PickTopRect<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickTopRect<PAIRS, R> *obj = memory.allocate<PickTopRect<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int PAIRS, typename R> class PickBottomRect: public PickFromList<PAIRS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& rect) const {
        return (((int)rect.y2) << 8) + rect.x1;
    }

    static PickBottomRect<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        PickBottomRect<PAIRS, R> *obj = memory.allocate<PickBottomRect<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int PAIRS, class T, class T2, class L> class FilterList: public Transform1<PAIRS, L, L> {
    virtual void recalc(const int pair) {
        L& res = this->r[pair];
        res.prepare();
        ListItem<T2 >* item = this->s1->r[pair].list;
        for(int i = 0; item && i < MAX_LIST_LENGTH; i++) {
            if (accept(item->val)) {
                T *nitem = res.newItem();
                process(nitem, item->val);
            }
            item = item->next;
        }
    }

    virtual bool accept(const T2& item) const=0;

    virtual void process(T* dest, T& src) {
        *dest = src;
    }
};

template<int PAIRS, typename R> class KeepNotPointsRect: public FilterList<PAIRS, Rect, Rect, RectList > {
public:
    virtual bool accept(const Rect& item) const {
        return item.width() > 1 || item.height() > 1;
    }    
    
    static KeepNotPointsRect<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        KeepNotPointsRect<PAIRS, R> *obj = memory.allocate<KeepNotPointsRect<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }    
};

template<int PAIRS, typename R> class KeepHorizontalLinesRect: public FilterList<PAIRS, Rect, Rect, RectList > {
public:
    virtual bool accept(const Rect& item) const {
        return item.width() > 1 || item.height() == 1;
    }

    static KeepHorizontalLinesRect<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        KeepHorizontalLinesRect<PAIRS, R> *obj = memory.allocate<KeepHorizontalLinesRect<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int PAIRS, typename R> class KeepVerticalLinesRect: public FilterList<PAIRS, Rect, Rect, RectList > {
public:
    virtual bool accept(const Rect& item) const {
        return item.width() == 1 || item.height() > 1;
    }

    static KeepVerticalLinesRect<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        KeepVerticalLinesRect<PAIRS, R> *obj = memory.allocate<KeepVerticalLinesRect<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int PAIRS, typename R> class KeepSquaresRect: public FilterList<PAIRS, Rect, Rect, RectList > {
public:
    virtual bool accept(const Rect& item) const {
        return item.width() == item.height();
    }

    static KeepSquaresRect<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        KeepSquaresRect<PAIRS, R> *obj = memory.allocate<KeepSquaresRect<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int PAIRS, typename R> class InflateRects: public FilterList<PAIRS, Rect, Rect, RectList > {
public:
    virtual bool accept(const Rect& item) const {
        return true;
    }

    virtual void process(Rect* dest, Rect& src) {
        dest->x1 = src.x1 - 1;
        dest->y1 = src.y1 - 1;
        dest->x2 = src.x2 + 1;
        dest->y2 = src.y2 + 1;
    }

    static InflateRects<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        InflateRects<PAIRS, R> *obj = memory.allocate<InflateRects<PAIRS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};



template<int PAIRS, typename R> class CountWhite: public Transform1<PAIRS, Num, Mono<R> >  {
public:
    virtual void recalc(const int pair) {
        this->r[pair].v = countWhite<R>(this->s1->r[pair].bitmap, this->s1->r[pair].height);
    }

    static CountWhite<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CountWhite<PAIRS, R> *obj = memory.allocate<CountWhite<PAIRS, R> >();
        obj->setData(data.mono1);
        return obj;
    }
};



class PartialGoal: public Hasheable {
public:
    virtual bool foundCandidate(Item *obj)=0;

    virtual bool isGoal() {
        return true;
    }
};

template<int PAIRS, typename R, class V> class PartialGoalParam: public PartialGoal {
public:
    TransformTempl<PAIRS, V>* goal;

    PartialGoalParam<PAIRS, R, V>(): goal(NULL) {
    }

    void setGoal(TransformTempl<PAIRS, V>* goal) {
        this->goal = goal;
        goal->recalcAll();
    }

    virtual long hash() const {
        return goal->hash();
    }

    virtual bool matches(const Item *obj) const {
        return goal->matches(obj);
    }

    virtual char getResultType() const {
        return 'G';
    }
};

template<int PAIRS, typename R, class FORWARD, class BACKWARD> class TransformGoal: public PartialGoalParam<PAIRS, R, Mono<R> > {
    PartialGoalParam<PAIRS, R, Mono<R> >* target;
    bool found;

public:
    void setTarget(PartialGoalParam<PAIRS, R, Mono<R> >* target) {
        this->target = target;
        this->found = false;
        TransformTempl<PAIRS, Mono<R> >* dest = target->goal;
        this->setGoal(this->createBackwardTrans(dest));
    }

    virtual bool foundCandidate(Item *src) {
        if (this->found || src->getResultType() != Mono<R>::type) {
            return false;
        }
        if (!this->matches(src)) {
            return false;
        }
        TransformTempl<PAIRS, Mono<R> >* src2 = (TransformTempl<PAIRS, Mono<R> >*)src;
        //TransformTempl<PAIRS, Mono<R> >* src2 = dynamic_cast<TransformTempl<PAIRS, Mono<R> >*>(src);
        //if (src2) {
            /*cout << "FOUND IDENTICAL " << typeid(*src2).name() << " " << typeid(*this).name() << endl;
            cout << src2->hash() << " " << this->hash() << " " << this->goal->hash() << endl;*/
            TransformTempl<PAIRS, Mono<R> >* dest = createForwardTrans(src2);
            //cout << dest->hash() << " " << target->goal->hash() << endl;
            bool found = target->foundCandidate(dest);
            if (found) {
                this->found = true;
            }
            return found;
        //}
        //return false;
    }

    TransformTempl<PAIRS, Mono<R> >* createForwardTrans(TransformTempl<PAIRS, Mono<R> >* src) {
        FORWARD* trans = memory.allocate<FORWARD>();
        trans->setData(src);
        trans->recalcAll();
        return trans;
    }

    TransformTempl<PAIRS, Mono<R> >* createBackwardTrans(TransformTempl<PAIRS, Mono<R> >* dest) {
        BACKWARD* trans = memory.allocate<BACKWARD>();
        trans->setData(dest);
        trans->recalcAll();
        return trans;
    }
};

template<int PAIRS, typename R> class Combiner: public PartialGoalParam<PAIRS, R, Image<R> > {
protected:
    TransformTempl<PAIRS, Mono<R> >* layers[LAST_POPULAR_COLOR + 1];
    TransformTempl<PAIRS, Col>* mostPopularCol;
    TransformTempl<PAIRS, Col>* secondPopularCol;
    TransformTempl<PAIRS, Col>* thirdPopularCol;

    TransformTempl<PAIRS, Col>* getColor(col_t color) const {
        if (color == MOST_POPULAR_COLOR) {
            return mostPopularCol;
        }
        if (color == SECOND_POPULAR_COLOR) {
            return secondPopularCol;
        }
        if (color == THIRD_POPULAR_COLOR) {
            return thirdPopularCol;
        }
        Col* cl = memory.allocate<Col>();
        cl->v = color;
        Source<PAIRS, Col>* col = memory.allocate<Source<PAIRS, Col> >();
        col->setAllData(cl);
        return col;
    }

    bool isReady() const {
        //cout << this->goal << endl;
        for (int pair = 0; pair < PAIRS; pair++) {
            uint16_t colors = this->goal->r[pair].colors &~ 1;
            for (int col = 1; col < COLORS; col++) {
                if (layers[col]) {
                    colors &=~ (((uint16_t)1) << col);
                }
            }
            if (layers[MOST_POPULAR_COLOR]) {
                colors &=~ (((uint16_t)1) << mostPopularCol->r[pair].v);
            }
            if (layers[SECOND_POPULAR_COLOR]) {
                colors &=~ (((uint16_t)1) << secondPopularCol->r[pair].v);
            }
            if (layers[THIRD_POPULAR_COLOR]) {
                colors &=~ (((uint16_t)1) << thirdPopularCol->r[pair].v);
            }
            if (colors != (uint16_t)0) {
                return false;
            }
        }
        return true;
    }

    Combiner<PAIRS, R>():
        mostPopularCol(NULL),
        secondPopularCol(NULL),
        thirdPopularCol(NULL) {
        memset(layers, 0, sizeof(layers[0]) * (LAST_POPULAR_COLOR + 1));
    }

public:
    virtual bool foundCandidate(Item *obj) {
        if (obj->getResultType() != Image<R>::type) {
            return false;
        }
        if (!this->matches(obj)) {
            return false;
        }

        TransformTempl<PAIRS, Image<R> >* trans = (TransformTempl<PAIRS, Image<R> >*)obj;
        //TransformTempl<PAIRS, Image<R> >* trans = dynamic_cast<TransformTempl<PAIRS, Image<R> >*>(obj);
        //if (trans) {
            cout << "found1" <<endl;
            throw trans;
        //}
        //return false;
    }

    virtual bool setChannel(int id, TransformTempl<PAIRS, Mono<R> >* trans)=0;
};



template<int PAIRS, typename R> class NegativeGoal:
    public TransformGoal<PAIRS, R, Negative<PAIRS, R>, Negative<PAIRS, R> > {
};

template<int PAIRS, typename R> class HorizontalFlipGoal:
    public TransformGoal<PAIRS, R, HorizontalFlip<PAIRS, R>, HorizontalFlip<PAIRS, R> > {
};

template<int PAIRS, typename R> class VerticalFlipGoal:
    public TransformGoal<PAIRS, R, VerticalFlip<PAIRS, R>, VerticalFlip<PAIRS, R> > {
};

template<int PAIRS, typename R> class RotateLeftGoal:
    public TransformGoal<PAIRS, R, RotateLeft<PAIRS, R>, RotateRight<PAIRS, R> > {
};

template<int PAIRS, typename R> class RotateRightGoal:
    public TransformGoal<PAIRS, R, RotateRight<PAIRS, R>, RotateLeft<PAIRS, R> > {
};

template<int PAIRS, typename R> class Rotate180Goal:
    public TransformGoal<PAIRS, R, Rotate180<PAIRS, R>, Rotate180<PAIRS, R> > {
};

template<int PAIRS, typename R> class CycleDownGoal:
    public TransformGoal<PAIRS, R, CycleDown<PAIRS, R>, CycleUp<PAIRS, R> > {
};

template<int PAIRS, typename R> class CycleUpGoal:
    public TransformGoal<PAIRS, R, CycleUp<PAIRS, R>, CycleDown<PAIRS, R> > {
};

template<int PAIRS, typename R> class CycleLeftGoal:
    public TransformGoal<PAIRS, R, CycleLeft<PAIRS, R>, CycleRight<PAIRS, R> > {
};

template<int PAIRS, typename R> class CycleRightGoal:
    public TransformGoal<PAIRS, R, CycleRight<PAIRS, R>, CycleLeft<PAIRS, R> > {
};


template<int PAIRS, typename R> class ColorChannelGoal: public PartialGoalParam<PAIRS, R, Mono<R> > {
    Combiner<PAIRS, R>* combiner;
    TransformTempl<PAIRS, Col>* col;
    col_t colIn, colOut;
    bool found;
public:
    void setData(Combiner<PAIRS, R>* combiner, col_t colIn, col_t colOut, TransformTempl<PAIRS, Col>* col) {
        this->combiner = combiner;
        this->colIn = colIn;
        this->colOut = colOut;
        this->col = col;
        this->found = false;
        this->setGoal(this->createBackwardTrans(combiner->goal));
        /*cout << "goal set " << colIn << " " << colOut << " " << this << " " << endl;
        col->print(0);
        this->goal->print(0);
        cout << "combiner goal" <<endl;
        combiner->goal->print(0);
        cout << "end goal" << endl;*/
    }

    virtual bool foundCandidate(Item *obj) {
        /*cout << "identical " << id << endl;
        cout << "goal hash " << this->goal->hash() << endl;
        this->goal->print(0);
        cout << "candidate hash " << obj->hash() << endl;
        ((Transform*)obj)->print(0);
        cout << "equality " << (*this->goal == ((Transform*)obj)) << endl;*/
        //cout << "FOUND IDENTICAL2 " << id << endl;

        //cout << typeid(*obj).name() << " " << combiner << endl;
        if (found || obj->getResultType() != Mono<R>::type) {
            return false;
        }
        if (!this->matches(obj)) {
            return false;
        }
        bool found = combiner->setChannel(colOut, (TransformTempl<PAIRS, Mono<R> >*)obj);
        if (found) {
            this->found = true;
        }
        return found;
        //return combiner->setChannel(colOut, dynamic_cast<TransformTempl<PAIRS, Mono<R> >*>(obj));
    }

    TransformTempl<PAIRS, Mono<R> >* createBackwardTrans(TransformTempl<PAIRS, Image<R> >* dest) {
        ColorChannel<PAIRS, R>* channel = memory.allocate<ColorChannel<PAIRS, R> >();
        channel->setData(dest, col);
        channel->recalcAll();

        if (colOut >= MOST_POPULAR_COLOR || colIn == colOut) {
            return channel;
        }

        Col * ncol = memory.allocate<Col>(PAIRS);
        for (int pair = 0; pair < PAIRS; pair++) {
            ncol[pair].v = colIn;
        }
        Source<PAIRS, Col>* s = memory.allocate<Source<PAIRS, Col> >();
        s->setAllData(ncol);

        ReplaceColorMono<PAIRS, R>* repl = memory.allocate<ReplaceColorMono<PAIRS, R> >();
        repl->setData(channel, s);
        repl->recalcAll();
        return repl;
    }
};

template<int PAIRS, typename R> class ColorChannelCombiner: public Combiner<PAIRS, R> {
    BoundsImage<PAIRS, R>* bounds;

public:
    ColorChannelCombiner<PAIRS, R>():
        Combiner<PAIRS, R> () {
    }

    void setColors(
        TransformTempl<PAIRS, Col>* mostPopularCol,
        TransformTempl<PAIRS, Col>* secondPopularCol,
        TransformTempl<PAIRS, Col>* thirdPopularCol)
    {
        this->bounds = memory.allocate<BoundsImage<PAIRS, R> >();
        bounds->setData(this->goal);
        bounds->recalcAll();
        this->mostPopularCol = mostPopularCol;
        this->secondPopularCol = secondPopularCol;
        this->thirdPopularCol = thirdPopularCol;
    }

    virtual bool setChannel(int id, TransformTempl<PAIRS, Mono<R> >* trans) {
        if (this->layers[id]) {
            return false;
        }
        //cout << "setChannel " << id << " " << this->mostPopularCol <<  " " << this->secondPopularCol << endl;
        this->layers[id] = trans;
        if (!this->isReady()) {
            return true;
        }
        //trans->print(0);
        //trans->print(1);

        //cout << "bounds " <<endl;
        //bounds->print(0);
        /*ConstImage<PAIRS, R> * ci=memory.allocate<ConstImage<PAIRS, R> >();
        ci->setData(bounds, getColor(0));
        ci->recalcAll();*/
        TransformTempl<PAIRS, Image<R> >* combo = NULL;
        for (col_t col = 1; col <= LAST_POPULAR_COLOR; col++) {
            if (this->layers[col]) {
                TransformTempl<PAIRS, Col>* color = this->getColor(col);
                if (combo) {
                    OverlayMono<PAIRS, R>* over = memory.allocate<OverlayMono<PAIRS, R> >();
                    over->setData(combo, this->layers[col], color);
                    combo = over;
                } else {
                    MonoToImage<PAIRS, R>* mti = memory.allocate<MonoToImage<PAIRS, R> >();
                    mti->setData(this->layers[col], color);
                    combo = mti;
                }
                combo->recalcAll();
                /*cout << "channel " << col << endl;
                cout << this->layers[col] << endl;
                cout << typeid(*this->layers[col]).name() << endl;
                this->layers[col]->print(0);
                cout << "color " << col << endl;
                color->print(0);*/
                //cout << combo << " " << layers[col] << " " << color << endl;
            }
        }
        if (!combo) {
            return true;
        }
        cout << "COMBO" << endl;
        /*for (int pair = 0; pair < PAIRS; pair++) {
            cout << "pair " << pair << endl;
            combo->print(pair);
            this->goal->print(pair);
        }*/
        if (this->goal->matches(combo)) {
            cout << "found2" <<endl;
            throw combo;
        } else {
            cout << "ERROR unequal" << endl;
            this->goal->print(0);
            combo->print(0);
        }
        return true;
    }
};

template<int PAIRS, typename R> class OverlayCombiner: public Combiner<PAIRS, R> {
    TransformTempl<PAIRS, Image<R> >* input;
    TransformTempl<PAIRS, Image<R> >* output;

public:
    OverlayCombiner<PAIRS, R>():
        Combiner<PAIRS, R> () {
    }

    bool setData(
        TransformTempl<PAIRS, Col>* mostPopularCol,
        TransformTempl<PAIRS, Col>* secondPopularCol,
        TransformTempl<PAIRS, Col>* thirdPopularCol,
        TransformTempl<PAIRS, Image<R> >* input,
        TransformTempl<PAIRS, Image<R> >* output
    ) {
        this->mostPopularCol = mostPopularCol;
        this->secondPopularCol = secondPopularCol;
        this->thirdPopularCol = thirdPopularCol;
        this->input = input;
        this->output = output;

        ImageDifference<PAIRS, R>* diff = memory.allocate<ImageDifference<PAIRS, R> >();
        diff->setData(output, input);
        diff->recalcAll();
        if (!diff->reversible) {
            return false;
        }
        /*cout << "attempt OverlayCombo" << endl;
        cout << "output" << endl;
        output->print(0);
        cout << "input" << endl;
        input->print(0);
        cout << "diff" << endl;
        diff->print(0);*/
        this->setGoal(diff);
        return true;
    }

    virtual bool setChannel(int id, TransformTempl<PAIRS, Mono<R> >* trans) {
        if (this->layers[id]) {
            return false;
        }
        this->layers[id] = trans;
        if (!this->isReady()) {
            return true;
        }
        /*cout << "delivered channel " << id << endl;
        trans->print(0);*/
        //trans->print(1);

        TransformTempl<PAIRS, Image<R> >* combo = input;
        for (col_t col = 1; col <= LAST_POPULAR_COLOR; col++) {
            if (this->layers[col]) {
                TransformTempl<PAIRS, Col>* color = this->getColor(col);
                OverlayMono<PAIRS, R>* over = memory.allocate<OverlayMono<PAIRS, R> >();
                over->setData(combo, this->layers[col], color);
                combo = over;
                combo->recalcAll();
            }
        }
        if (combo->matches(output)) {
            cout << "COMBO" << endl;
            /*for (int pair = 0; pair < PAIRS; pair++) {
                combo->print(pair);
                this->goal->print(pair);
            }*/
            cout << "found3" <<endl;
            throw combo;
        } else {
            cout << "ERROR: unsuccessful combo" << endl;
            cout << combo->hash() << " " << output->hash() << endl;
            for (int pair = 0; pair < PAIRS; pair++) {
                cout << "pair " << pair << endl;
                combo->print(pair);
                output->print(pair);
            }
            cout<< "<end>" << endl;
            cout << "input" << endl;
            input->print(0);
            for (col_t col = 1; col <= LAST_POPULAR_COLOR; col++) {
                if (this->layers[col]) {
                    cout << "layer " << col << endl;
                    this->layers[col]->print(0);
                }
            }
            cout << "combo" << endl;
            combo->print(0);
            cout << "goal" << endl;
            this->goal->print(0);
            cout << "output" << endl;
            output->print(0);
            cout<< "<end>" << endl;
        }
        return true;
    }
};

template<int PAIRS, typename R> class CropCombiner: public Item {
    TransformTempl<PAIRS, Image<R> >* input;
    TransformTempl<PAIRS, Image<R> >* output;
    TransformTempl<PAIRS, RectList >* rects;

public:
    CropCombiner<PAIRS, R>() {
    }

    virtual char getResultType() const {
        return '!';
    }

    virtual bool isGoal() {
        return true;
    }

    bool setDataAndAddGoals(
        TransformTempl<PAIRS, Image<R> >* input,
        TransformTempl<PAIRS, Image<R> >* output,
        TransformTempl<PAIRS, RectList >* rects,
        HashSet &set
    ) {
        this->input = input;
        this->output = output;
        this->rects = rects;

        ListItem<Rect>* pos[PAIRS];
        int pair;
        for (pair = 0; pair < PAIRS; pair++) {
            pos[pair] = rects->r[pair].list;
        }
        int max = 0;
        MemState state = memory.save();
        Source<PAIRS, Rect> *rect = memory.allocate<Source<PAIRS, Rect> >();
        do {
            for (pair = 0; pair < PAIRS; pair++) {
                rect->setData(pair, &pos[pair]->val);
            }

            set.addGoalAt(this, rect->hash());

            for (pair = 0; pair < PAIRS; pair++) {
                pos[pair] = pos[pair]->next;
                if (pos[pair] != NULL) {
                    break;
                }
                pos[pair] = rects->r[pair].list;
            }
            max++;
        } while(pair < PAIRS && max < 1000);
        memory.restore(state);

        return true;
    }

    virtual bool matches(const Item *obj) const {
        if (obj->getResultType() != Rect::type) {
            return false;
        }
        const TransformTempl<PAIRS, Rect>* rect = (const TransformTempl<PAIRS, Rect>*)obj;
        /*const TransformTempl<PAIRS, Rect>* rect = dynamic_cast<const TransformTempl<PAIRS, Rect>*>(obj);
        if (rect == NULL) {
            return false;
        }*/
        for (int pair = 0; pair < PAIRS; pair++) {
            if (!rects->r[pair].contains(rect->r[pair])) {
                return false;
            }
        }
        return true;
    }

    virtual bool foundCandidate(Item *obj) {
        if (!matches(obj)) {
            return false;
        }
        TransformTempl<PAIRS, Rect>* rect = (TransformTempl<PAIRS, Rect>*)obj;
        /*TransformTempl<PAIRS, Rect>* rect = dynamic_cast<const TransformTempl<PAIRS, Rect>*>(obj);
        if (rect == NULL) {
            return false;
        }*/
        CropImage<PAIRS, R>* combo = memory.allocate<CropImage<PAIRS, R> >();
        combo->setData(input, rect);
        combo->recalcAll();
        if (combo->matches(output)) {
            cout << "COMBO" << endl;
            /*for (int pair = 0; pair < PAIRS; pair++) {
                combo->print(pair);
                this->goal->print(pair);
            }*/
            cout << "found4" <<endl;
            throw combo;
        } else {
            cout << "ERROR: unsuccessful combo 2" << endl;
            cout << combo->hash() << " " << output->hash() << endl;
            for (int pair = 0; pair < PAIRS; pair++) {
                cout << "pair " << pair << endl;
                input->print(pair);
                rect->print(pair);
                combo->print(pair);
                output->print(pair);
            }
            cout<< "<end>" << endl;
        }
        return true;
    }
};

struct Grid {
    int width;
    int height;
    col_t** grid;
    col_t cols[3];

    void print() const {
        static const char* symb = "0123456789ABC?#.";
        cout << "Grid " << width << "x" << height << endl;
        for (int y = 1; y <= height; y++) {
            for (int x = 1; x <= width; x++) {
                cout << symb[grid[y][x]];
            }
            cout << endl;
        }
    }

    uint32_t encodeNeighbors(int x, int y) const {
        const col_t* prow = grid[y - 1];
        const col_t* crow = grid[y];
        const col_t* nrow = grid[y + 1];
        return
            (((uint32_t) prow[x - 1])      ) | (((uint32_t) prow[x]) <<  4) | (((uint32_t) prow[x + 1]) <<  8) |
            (((uint32_t) crow[x - 1]) << 12) |                                (((uint32_t) crow[x + 1]) << 16) |
            (((uint32_t) nrow[x - 1]) << 20) | (((uint32_t) nrow[x]) << 24) | (((uint32_t) nrow[x + 1]) << 28);
    }

    template<typename R> void setData(Image<R>* img,
        uint16_t constColors) {
        col_t cols[3];
        img->getPopularColors(cols, constColors);
        setData<R>(img, cols);
    }

    template<typename R> void setData(Image<R>* img,
        col_t cols[3]) {
        this->width = img->width;
        this->height = img->height;
        const int width2 = img->width + 2;
        const int height2 = img->height + 2;
        memcpy(this->cols, cols, sizeof(this->cols));

        grid = memory.allocate<col_t*>(height2);
        for (int y = 0; y < height2; y++) {
            col_t* row = memory.allocate<col_t>(width2);
            if (y == 0 || y == height + 1) {
                for (int x = 1; x <= width; x++) {
                    row[x] = BORDER;
                }
            } else {
                if (img != NULL) {
                    for (int x = 1; x <= width; x++) {
                        col_t c = img->getColorAt(x - 1, y - 1);
                        if (cols[0] > 0 && c == cols[0]) {
                            c = MOST_POPULAR_COLOR;
                        } else if (cols[1] > 0 && c == cols[1]) {
                            c = SECOND_POPULAR_COLOR;
                        } else if (cols[2] > 0 && c == cols[2]) {
                            c = THIRD_POPULAR_COLOR;
                        }
                        row[x] = c;
                    }
                } else {
                    for (int x = 1; x <= width; x++) {
                        row[x] = EMPTY_CELL;
                    }
                }
            }
            row[0] = row[width + 1] = BORDER;
            grid[y] = row;
        }
    }

    col_t decodeColor(col_t col) const {
        if (col == MOST_POPULAR_COLOR) {
            return cols[0];
        } else if (col == SECOND_POPULAR_COLOR) {
            return cols[1];
        } else if (col == THIRD_POPULAR_COLOR) {
            return cols[2];
        } else if (col == EMPTY_CELL) {
            return 0;
        }
        return col;
    }
};

template<int PAIRS, typename R> class TaskParameterized;

template<int PAIRS, typename R> class CarpetPatching: public Transform1<PAIRS, Image<R>, Image<R> >  {
public:
    virtual void recalc(const int pair) {
        const Image<R> &c1 = this->s1->r[pair];
        const int width = c1.width;
        const int height = c1.height;
        const int width2 = width >> 1;
        const int height2 = height >> 1;
        Image<R> &res = this->r[pair];
        res.prepare(c1);
        //cout << "start " << pair << endl;
        //c1.print();
        //cout << width << " " <<sizeof(R) << endl;

        col_t grid[MAX_SIZE][MAX_SIZE];
        for (int y = 0; y < height; y++) {
            col_t* row = grid[y];
            for (int x = 0; x < width; x++) {
                col_t c = c1.getColorAt(x, y);
                row[x] = c;
            }
        }

        col_t rules[MAX_SIZE][MAX_SIZE];
        bool ok = false;
        int bestQx, bestQy;
        for (int qy = 1; qy <= height2 + 1 && !ok; qy++) {
            if (qy > height2) {
                qy = height;
            }
            for (int qx = 1; qx <= width2 + 1 && !ok; qx++) {
                if (qx > width2) {
                    qx = width;
                    if (qy > height2) {
                        continue;
                    }
                }
                ok = true;
                for (int y = 0; y < qy && ok; y++) {
                    for (int x = 0; x < qx && ok; x++) {
                        col_t col = 0;
                        for (int y2 = y; y2 < height && ok; y2 += qy) {
                            for (int x2 = x; x2 < width; x2 += qx) {
                                col_t c = grid[y2][x2];
                                if (c) {
                                    //cout << "y2=" << y2 << " x2=" << x2 << " c=" << (int)c << " cols[c]=" << (int)cols[c]
                                      //  << " qx=" << qx << " qy=" << qy << " x=" << x << " y=" << y << endl;
                                    if (!col) {
                                        col = c;
                                    } else if (col != c) {
                                        ok = false;
                                        break;
                                    }
                                }
                            }
                        }
                        rules[y][x] = col;
                    }
                }
                if (ok) {
                    bestQx = qx;
                    bestQy = qy;
                }
            }
        }
        //cout << ok << " " << bestQx << "x" << bestQy << endl;

        if (ok) {
            uint16_t colors = 0;
            for (int y = 0; y < bestQy; y++) {
                for (int x = 0; x < bestQx; x++) {
                    colors |= (1 << rules[y][x]);
                }
            }
            R* layers[COLORS];
            for (int c = 0; c < COLORS; c++) {
                if (colors & (1 << c)) {
                    layers[c] = memory.allocate<R>(height);
                    memset(layers[c], 0, sizeof(R) * height);
                } else {
                    layers[c] = NULL;
                }
            }

            for (int y = 0; y < height; y++) {
                R mask = 1;
                col_t *rules2 = rules[y % bestQy];
                for (int x = 0; x < width; x++) {
                    col_t c = rules2[x % bestQx];
                    //cout << x << " " << y << " " << (int)c << endl;
                    layers[c][y] |= mask;
                    mask <<= 1;
                }
            }

            res.colors = colors;
        } else {
            res.colors = 1;
            memory.allocate<R>(height);
            res.createBackground();
        }
        //c1.print();
        //res.print();
    }

    static CarpetPatching<PAIRS, R>* create(TestData<PAIRS, R> &data) {
        CarpetPatching<PAIRS, R> *obj = memory.allocate<CarpetPatching<PAIRS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~CarpetPatching() {};
};

template<int PAIRS, typename R> Image<R>* rulesModulo(TaskParameterized<PAIRS, R>* task, bool usePopularColors) {
    const int pairs = task->inputSize;
    MemState memState = memory.save();
    Grid** input = memory.allocate<Grid*>(pairs);
    Grid** output = memory.allocate<Grid*>(pairs);

    const uint16_t constColors = usePopularColors ? task->getCommonColors() : -1;
    int maxHeight = 20;
    int maxWidth = 20;
    for (int pair = 0; pair < pairs; pair++) {
        Image<R> *inputImg = task->inputImages[pair];
        Grid *inputGrid = memory.allocate<Grid>();
        inputGrid->setData(inputImg, constColors);
        input[pair] = inputGrid;

        Image<R> *outputImg = task->outputImages[pair];
        Grid *outputGrid = memory.allocate<Grid>();
        outputGrid->setData(outputImg, inputGrid->cols);
        output[pair] = outputGrid;

        if (inputImg->width < maxWidth) {
            maxWidth = inputImg->width;
        }
        if (inputImg->height < maxHeight) {
            maxHeight = inputImg->height;
        }

        /*cout << "pair " << pair << endl;
        input[pair]->print();
        output[pair]->print();*/
    }

    bool ok = false;
    col_t rules[MAX_SIZE + 1][MAX_SIZE + 1][16];
    int bestMode = 0, bestQx = -1, bestQy = -1;
    for (int mode = 0; mode < 4 && !ok; mode++) {
        for (int qy = 1; qy <= maxHeight && !ok; qy++) {
            for (int qx = 1; qx <= maxWidth && !ok; qx++) {
                ok = true;
                for (int y = 0; y < qy && ok; y++) {
                    for (int x = 0; x < qx && ok; x++) {
                        memset(rules[y][x], EMPTY_CELL, sizeof(col_t[COLORS]));
                        for (int pair = 0; pair < pairs && ok; pair++) {
                            Grid *inp = input[pair];
                            Grid *out = output[pair];
                            const int width = inp->width;
                            const int height = inp->height;
                            for (int y2 = y + 1; y2 <= height && ok; y2 += qy) {
                                int y3 = (mode & 2) ? height + 1 - y2 : y2;
                                for (int x2 = x + 1; x2 <= width; x2 += qx) {
                                    int x3 = (mode & 1) ? width + 1 - x2 : x2;
                                    col_t c = out->grid[y3][x3];
                                    //if (qy == 6 && qx == 6 && y == 0 && x == 1)
                                      //  cout << y2 << " " << x2 << " " << pair << " " << x2 << " " <<y2 << " " <<(int)inp->grid[y2][x2] << " " << (int)c << endl;
                                    col_t *col = &rules[y][x][inp->grid[y3][x3]];
                                    if (*col == EMPTY_CELL) {
                                        *col = c;
                                    } else if (*col != c) {
                                        ok = false;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
                if (ok) {
                    bestQx = qx;
                    bestQy = qy;
                    bestMode = mode;
                }
            }
        }
    }
    memory.restore(memState);
    //cout << ok << " " << bestMode << " " << bestQx << "x" << bestQy << endl;

    if (!ok) {
        return NULL;
    }

    Image<R> * res = memory.allocate<Image<R> >(task->testSize);
    for (int pair = 0; pair < task->testSize; pair++) {
        Image<R> *inputImg = task->testInput[pair];
        Grid *inp = memory.allocate<Grid>();
        inp->setData(inputImg, constColors);
        const int width = inp->width;
        const int height = inp->height;

        res[pair].prepare(width, height);

        uint16_t colors = 0;
        for (int y = 0; y < height; y++) {
            int yq = (bestMode & 2) ? (height - 1 - y) % bestQy : y % bestQy;
            for (int x = 0; x < width; x++) {
                int xq = (bestMode & 1) ? (width - 1 - x) % bestQx : x % bestQx;
                colors |= (1 << inp->decodeColor(rules[yq][xq][inp->grid[y + 1][x + 1]]));
            }
        }
        R* layers[COLORS];
        for (int c = 0; c < COLORS; c++) {
            if (colors & (1 << c)) {
                layers[c] = memory.allocate<R>(height);
                memset(layers[c], 0, sizeof(R) * height);
            } else {
                layers[c] = NULL;
            }
        }

        for (int y = 0; y < height; y++) {
            R mask = 1;
            int yq = (bestMode & 2) ? (height - 1 - y) % bestQy : y % bestQy;
            for (int x = 0; x < width; x++) {
                int xq = (bestMode & 1) ? (width - 1 - x) % bestQx : x % bestQx;
                col_t c = inp->decodeColor(rules[yq][xq][inp->grid[y + 1][x + 1]]);
                //if ( y == 0 && x == 1)
                    //cout << x << " " << y << " " << (xq) << " " << yq << " " << (int)inp->grid[y + 1][x + 1]
                      //<< " " << (int)rules[yq][xq][inp->grid[y + 1][x + 1]] << " " << (int)c << endl;
                layers[c][y] |= mask;
                mask <<= 1;
            }
        }

        res[pair].colors = colors;
        /*cout << "test " << pair << " " << (int)inp->cols[0]  << (int)inp->cols[1]  << (int)inp->cols[2] <<endl;
        task->testInput[pair]->print();
        inp->print();
        task->testOutput[pair]->print();
        res[pair].print();*/
    }
    return res;
}


struct Place {
    uint32_t neighbors;
    col_t center;
};

struct Position {
    int x;
    int y;
};

template<int PAIRS, typename R> class CellularAutomata {
    TaskParameterized<PAIRS, R>* task;

    uint16_t constColors;
    Place *lookupTable;
    int size;

    static uint32_t encodeMask(uint32_t neighbors) {
        const uint32_t n1 = (neighbors >> 1) & neighbors;
        const uint32_t n2 = ((n1 >> 2) & n1) & 0x11111111;
        return ~(n2 * 15);
    }
public:
    void setTask(TaskParameterized<PAIRS, R>* task) {
        this->task = task;
    }

    void learn() {
        int area = 0;
        for (int pair = 0; pair < task->inputSize; pair++) {
            Image<R> *outputImg = task->outputImages[pair];
            area += outputImg->width * outputImg->height;
        }
        this->lookupTable = memory.allocate<Place>(area);

        MemState memState = memory.save();

        int pos = 0;
        this->constColors = task->getCommonColors();
        for (int pair = 0; pair < task->inputSize; pair++) {

            Image<R> *outputImg = task->outputImages[pair];
            Grid *output = memory.allocate<Grid>();
            output->setData(outputImg, constColors);

            for (int y = 1; y <= output->height; y++) {
                for (int x = 1; x <= output->width; x++) {
                    lookupTable[pos].neighbors = output->encodeNeighbors(x, y);
                    lookupTable[pos].center = output->grid[y][x];
                    pos++;
                }
            }
        }
        this->size = pos;

        memory.restore(memState);
    }

    col_t lookup(const uint32_t neighbors) const {
        const uint32_t mask = encodeMask(neighbors);
        uint32_t maskI = 15;
        for (int i = 0; i < 6; i++) {
            if ((mask & maskI) != 0) {
                uint32_t maskJ = maskI << 4;
                for (int j = i + 1; j < 7; j++) {
                    if ((mask & maskJ) != 0) {
                        uint32_t maskK = maskJ << 4;
                        for (int k = j + 1; k < 8; k++) {
                            if ((mask & maskK) != 0) {
                                col_t c = lookup(neighbors, maskI | maskJ | maskK);
                                if (c != EMPTY_CELL) {
                                    return c;
                                }
                            }
                            maskK <<= 4;
                        }
                    }
                    maskJ <<= 4;
                }
            }
            maskI <<= 4;
        }
        maskI = 15;
        for (int i = 0; i < 8; i++) {
            if ((mask & maskI) != 0) {
                uint32_t maskJ = maskI << 4;
                for (int j = i + 1; j < 8; j++) {
                    if ((mask & maskJ) != 0) {
                        col_t c = lookup(neighbors, maskI | maskJ);
                        if (c != EMPTY_CELL) {
                            return c;
                        }
                    }
                    maskJ <<= 4;
                }
            }
            maskI <<= 4;
        }
        maskI = 15;
        for (int i = 0; i < 8; i++) {
            if ((mask & maskI) != 0) {
                col_t c = lookup(neighbors, maskI);
                if (c != EMPTY_CELL) {
                    return c;
                }
            }
            maskI <<= 4;
        }
        return lookup(neighbors, mask);
    }

    col_t lookup(uint32_t neighbors, const uint32_t mask) const {
        neighbors &= mask;
        col_t res = EMPTY_CELL;
        for (int i = 0; i < size; i++) {
            if ((lookupTable[i].neighbors & mask) == neighbors) {
                col_t c = lookupTable[i].center;
                if (res == EMPTY_CELL) {
                    res = c;
                } else if (res != c) {
                    return EMPTY_CELL;
                }
             }
        }
        return res;
    }

    void predict(Grid *input) {
        const int width = input->width;
        const int height = input->height;
        const int width2 = width + 2;
        const int height2 = height + 2;

        const int queueCapacity = width * height + 1;
        Position * queue = memory.allocate<Position>(queueCapacity);
        int start = 0;
        int end = 0;

        const int queuedSize = width2 * height2;
        bool * queued = memory.allocate<bool>(queuedSize);
        memset(queued, 0, sizeof(bool) * queuedSize);

        int cntEmpty = 0;
        for (int y = 1; y <= height; y++) {
            for (int x = 1; x <= width; x++) {
                if (input->grid[y][x] == 0) {
                    input->grid[y][x] = EMPTY_CELL;
                    queue[end].x = x;
                    queue[end].y = y;
                    end = (end + 1) % queueCapacity;
                    queued[y * width2 + x] = true;
                    cntEmpty++;
                }
            }
        }

    
        while (start != end) {
            int x = queue[start].x;
            int y = queue[start].y;
            start = (start + 1) % queueCapacity;
            queued[y * width2 + x] = false;
            if (input->grid[y][x] == EMPTY_CELL) {
                uint32_t neighbors = input->encodeNeighbors(x, y);
                col_t prediction = lookup(neighbors);
                //cout << "pred " << x << " " << y << " " << (int)prediction << " " << neighbors << endl;
                if (prediction != EMPTY_CELL) {
                    input->grid[y][x] = prediction;
                    cntEmpty--;
                    for (int y1 = y - 1; y1 <= y + 1; y1++) {
                        for (int x1 = x - 1; x1 <= x + 1; x1++) {
                            if (input->grid[y1][x1] == EMPTY_CELL && !queued[y1 * width2 + x1]) {
                                queue[end].x = x1;
                                queue[end].y = y1;
                                end = (end + 1) % queueCapacity;
                                queued[y1 * width2 + x1] = true;
                            }
                        }
                    }
                }
            }
        }
    }

    Image<R>* predict() {
        Image<R>* res = memory.allocate<Image<R> >(task->testSize);
        for (int pair = 0; pair < task->testSize; pair++) {
            Image<R> *inputImg = task->testInput[pair];
            Grid *inp = memory.allocate<Grid>();
            inp->setData(inputImg, constColors);
            const int width = inp->width;
            const int height = inp->height;

            predict(inp);

            res[pair].prepare(width, height);

            uint16_t colors = 0;
            for (int y = 0; y < height; y++) {
                for (int x = 0; x < width; x++) {
                    colors |= (1 << inp->decodeColor(inp->grid[y + 1][x + 1]));
                }
            }
            R* layers[COLORS];
            for (int c = 0; c < COLORS; c++) {
                if (colors & (1 << c)) {
                    //cout << "layer " << c << " " << (colors & (1 << c)) << " " << height << endl;
                    layers[c] = memory.allocate<R>(height);
                    memset(layers[c], 0, sizeof(R) * height);
                } else {
                    //cout << "layer " << c << " " << (colors & (1 << c)) << " null" << endl;
                    layers[c] = NULL;
                }
            }

            for (int y = 0; y < height; y++) {
                R mask = 1;
                for (int x = 0; x < width; x++) {
                    col_t c = inp->decodeColor(inp->grid[y + 1][x + 1]);
                    //if ( y == 0 && x == 1)
                    //    cout << x << " " << y << " " << (int)inp->grid[y + 1][x + 1]
                      //    << " " << (int)c << endl;
                    layers[c][y] |= mask;
                    mask <<= 1;
                }
            }

            res[pair].colors = colors;
            /*cout << "test " << pair << " " << (int)inp->cols[0]  << (int)inp->cols[1]  << (int)inp->cols[2] <<endl;
            task->testInput[pair]->print();
            inp->print();
            task->testOutput[pair]->print();
            res[pair].print();*/
        }
        return res;
    }

    Image<R>* process(TaskParameterized<PAIRS, R>* task) {
        setTask(task);
        learn();
        return predict();
    }
};

template<typename R> Image<R>* text2image(int width, const int height, const std::string arr[]) {
    bool present[COLORS] = {false};
    for (int y = 0; y < height; y++) {
        const std::string row = arr[y];
        for (int x = 0; x < width; x++) {
            const col_t c = row[x] - '0';
            present[c] = true;
        }
    }

    Image<R> *img = memory.allocate<Image<R> >();
    img->prepare(width, height);

    R* bitmaps[COLORS];
    uint16_t colors = 0;
    uint16_t mask = 1;
    for (int c = 0; c < COLORS; c++) {
        if (present[c]) {
            bitmaps[c] = memory.allocate<R>(height);
            memset(bitmaps[c], 0, height * sizeof(R));
            colors |= mask;
        }
        mask <<= 1;
    }
    img->colors = colors;

    for (int y = 0; y < height; y++) {
        const std::string row = arr[y];
        for (int x = 0; x < width; x++) {
            const col_t c = row[x] - '0';
            bitmaps[c][y] |= (((R) 1) << x);
        }
    }

    return img;
}

typedef uint16_t test_t;
Transform * text2source(int height, const std::string* arr) {
    int width = 0;
    for (int y = 0; y < height; y++) {
        const int len = arr[y].length();
        if (len > width) {
            width = len;
        }
    }

    if (width <= 8) {
        Source<1, Image<uint8_t> > *res = memory.allocate<Source<1, Image<uint8_t> > >();
        res->setData(0, text2image<uint8_t> (width, height, arr));
        return res;
    } else if (width <= 16) {
        Source<1, Image<uint16_t> > *res = memory.allocate<Source<1, Image<uint16_t> > >();
        res->setData(0, text2image<uint16_t> (width, height, arr));
        return res;
    } else if (width <= 32) {
        Source<1, Image<uint32_t> > *res = memory.allocate<Source<1, Image<uint32_t> > >();
        res->setData(0, text2image<uint32_t> (width, height, arr));
        return res;
    } else if (width <= 64) {
        Source<1, Image<uint64_t> > *res = memory.allocate<Source<1, Image<uint64_t> > >();
        res->setData(0, text2image<uint64_t> (width, height, arr));
        return res;
    } else {
        return NULL;
    }
}

uint64_t rand15() {
    return rand() & 32767;
}

template<typename R> R* randomBitmap(int width, const int height) {
    R* bitmap = memory.allocate<R>(height);
    const R mask = bitmask<R>(width);
    for (int y = 0; y < height; y++) {
        uint64_t r = (((((((rand15() << 15) | rand15()) << 15) | rand15()) << 15) | rand15()) << 15) | rand15();
        bitmap[y] = r & mask;
    }
    return bitmap;
}

template<int PAIRS, typename R> Image<R>* randomImage(int width1, const int height1) {
    int width = rand() % (width1 + 1);
    int height = rand() % (height1 + 1);
    Image<R> *img = memory.allocate<Image<R> >(PAIRS);

    for (int pair = 0; pair < PAIRS; pair++) {
        const int col1 = 1 + rand() % (COLORS - 3);
        const int col2 = col1 + 1 + rand() % (COLORS - 2 - col1);
        const int col3 = col2 + 1 + rand() % (COLORS - 1 - col2);

        new (img + pair) Image<R>();
        img[pair].prepare(width, height);
        img[pair].colors = 1 | (1 << col1) | (1 << col2) | (1 << col3);

        memory.allocate<R>(height);
        R* bitmaps[3] = {
            randomBitmap<R>(width, height),
            randomBitmap<R>(width, height),
            randomBitmap<R>(width, height)
        };
        for (int a = 0; a < 3; a++) {
            for (int b = a + 1; b < 3; b++) {
                resetInPlace<R>(bitmaps[b], bitmaps[a], height);
            }
        }
        img[pair].createBackground();

        if (!img[pair].verify()) {
            cout << "error in random image, pair " << pair << endl;
            img[pair].printBitmaps();
            throw "error in random image";
        }
    }
    return img;
}

template<int PAIRS> Num* randomNum() {
    Num * num = memory.allocate<Num>(PAIRS);
    for (int pair = 0; pair < PAIRS; pair++) {
        num[pair].v = rand() % 30;
    }
    return num;
}

template<int PAIRS> Col* randomColor() {
    Col * col = memory.allocate<Col>(PAIRS);
    for (int pair = 0; pair < PAIRS; pair++) {
        col[pair].v = rand() % (COLORS + 1) - 1;
    }
    return col;
}

template<int PAIRS, typename R> Mono<R>* randomMono(const int width1, const int height1) {
    int width = rand() % (width1 + 1);
    int height = rand() % (height1 + 1);
    Mono<R> * mono = memory.allocate<Mono<R> >(PAIRS);
    for (int pair = 0; pair < PAIRS; pair++) {
        col_t col = rand() % (COLORS + 1) - 1;
        new (mono + pair) Mono<R>();
        if (rand() % 10 != 0) {
            R* dest = mono[pair].prepare(width, height, col);
            R* bitmap = randomBitmap<R>(width, height);
            memcpy(dest, bitmap, height * sizeof(R));
        } else {
            mono[pair].prepareEmpty(width, height, col);
        }

        if (!mono[pair].verify()) {
            cout << "error in random mono " << pair << endl;
            throw "error in random mono";
        }
    }
    return mono;
}

template<int PAIRS> Pos* randomPos(const int width, const int height) {
    Pos *pos = memory.allocate<Pos>(PAIRS);
    for (int pair = 0; pair < PAIRS; pair++) {
        pos[pair].x = width ? rand() % width : 0;
        pos[pair].y = height ? rand() % height : 0;
    }
    return pos;
}

template<int PAIRS> Rect* randomRect(const int width, const int height) {
    Rect *r = memory.allocate<Rect>(PAIRS);
    for (int pair = 0; pair < PAIRS; pair++) {
        r[pair].x1 = width ? rand() % width : 0;
        r[pair].x2 = r[pair].x1 + rand() % (width - r[pair].x1 + 1);
        r[pair].y1 = height ? rand() % height : 0;
        r[pair].y2 = r[pair].y1 + rand() % (height - r[pair].y1 + 1);
    }
    return r;
}

template<int PAIRS> Bool* randomBool() {
    Bool *b = memory.allocate<Bool>(PAIRS);
    for (int pair = 0; pair < PAIRS; pair++) {
        b[pair].v = (rand() & 1) == 1;
    }
    return b;
}


template<int PAIRS, typename R> struct TestData {
    TransformTempl<PAIRS, Image<R> >* img1;
    TransformTempl<PAIRS, Image<R> >* img2;
    TransformTempl<PAIRS, Mono<R> >* mono1;
    TransformTempl<PAIRS, Mono<R> >* mono2;
    TransformTempl<PAIRS, Num>* n1;
    TransformTempl<PAIRS, Num>* n2;
    TransformTempl<PAIRS, Num>* n3;
    TransformTempl<PAIRS, Col>* c1;
    TransformTempl<PAIRS, Col>* c2;
    TransformTempl<PAIRS, Pos>* p1;
    TransformTempl<PAIRS, Pos>* p2;
    TransformTempl<PAIRS, Rect>* r1;
    TransformTempl<PAIRS, Rect>* r2;
    TransformTempl<PAIRS, Bool>* b1;
    TransformTempl<PAIRS, Bool>* b2;
    TransformTempl<PAIRS, MonoList<R> >* monoList;
    TransformTempl<PAIRS, RectList >* rectList;
};

template<int PAIRS, class T, typename R>bool test(std::string descr, T* (*create)(TestData<PAIRS, R> &data), const int width, const int height) {
    cout << descr << endl;

    TestData<PAIRS, R> d;

    long lastHash = 0;
    bool hashDiffs = false;
    for (int i = 0; i < 5000; i++) {
        int width1 = rand() % (width + 1);
        int height1 = rand() % (height + 1);
        Image<R>* limg1 = randomImage<PAIRS, R>(width1, height1);
        d.img1 = memory.allocate<Source<PAIRS, Image<R> > >();
        d.img1->setAllData(limg1);
        Image<R>* limg2 = randomImage<PAIRS, R>(width1, height1);
        d.img2 = memory.allocate<Source<PAIRS, Image<R> > >();
        d.img2->setAllData(limg2);
        Rect* lr1 = randomRect<PAIRS>(width1, height1);
        d.r1 = memory.allocate<Source<PAIRS, Rect> >();
        d.r1->setAllData(lr1);
        Rect* lr2 = randomRect<PAIRS>(width1, height1);
        d.r2 = memory.allocate<Source<PAIRS, Rect> >();
        d.r2->setAllData(lr2);
        Mono<R>* lmono1 = randomMono<PAIRS, R>(width1, height1);
        d.mono1 = memory.allocate<Source<PAIRS, Mono<R> > >();
        d.mono1->setAllData(lmono1);
        Mono<R>* lmono2 = randomMono<PAIRS, R>(width1, height1);
        d.mono2 = memory.allocate<Source<PAIRS, Mono<R> > >();
        d.mono2->setAllData(lmono2);

        MonoList<R>* lmonoList = memory.allocate<MonoList<R> >();
        lmonoList->prepare();
        int monoListSize = rand() % 10;
        for (int i = 0; i < monoListSize; i++) {
            MonoRect<R> *mr1 = lmonoList->newItem();
            Mono<R>* lmono = randomMono<PAIRS, R>(width1, height1);
            mr1->mono = *lmono;
            Rect* lr = randomRect<PAIRS>(width, height);
            mr1->rect = *lr;
        }
        d.monoList = memory.allocate<Source<PAIRS, MonoList<R> > >();
        d.monoList->setAllData(lmonoList);

        Num *lnum1 = randomNum<PAIRS>();
        d.n1 = memory.allocate<Source<PAIRS, Num> >();
        d.n1->setAllData(lnum1);
        Num *lnum2 = randomNum<PAIRS>();
        d.n2 = memory.allocate<Source<PAIRS, Num> >();
        d.n2->setAllData(lnum2);
        Num *lnum3 = randomNum<PAIRS>();
        d.n3 = memory.allocate<Source<PAIRS, Num> >();
        d.n3->setAllData(lnum3);
        Col *lcol1 = randomColor<PAIRS>();
        d.c1 = memory.allocate<Source<PAIRS, Col> >();
        d.c1->setAllData(lcol1);
        Col *lcol2 = randomColor<PAIRS>();
        d.c2 = memory.allocate<Source<PAIRS, Col> >();
        d.c2->setAllData(lcol2);
        Pos *lpos1 = randomPos<PAIRS>(width, height);
        d.p1 = memory.allocate<Source<PAIRS, Pos> >();
        d.p1->setAllData(lpos1);
        Pos *lpos2 = randomPos<PAIRS>(width, height);
        d.p2 = memory.allocate<Source<PAIRS, Pos> >();
        d.p2->setAllData(lpos2);
        Bool* lb1 = randomBool<PAIRS>();
        d.b1 = memory.allocate<Source<PAIRS, Bool> >();
        d.b1->setAllData(lb1);
        Bool* lb2 = randomBool<PAIRS>();
        d.b2 = memory.allocate<Source<PAIRS, Bool> >();
        d.b2->setAllData(lb2);

        RectList* lrectList = memory.allocate<RectList>();
        lrectList->prepare();
        int rectListSize = rand() % 10;
        for (int i = 0; i < rectListSize; i++) {
            *lrectList->newItem() = *randomRect<PAIRS>(width, height);
        }
        d.rectList = memory.allocate<Source<PAIRS, RectList> >();
        d.rectList->setAllData(lrectList);

        T* oper = create(d);
        for (int pair = 0; pair < PAIRS; pair++) {
            oper->Transform::recalcWithAncestors(pair);
            if (!oper->r[pair].verify()) {
                cout << "ERROR " << pair << endl;
                //oper->r[pair].print();
                limg1->printBitmaps();
                //cout << "aaa";
                //limg2->printBitmaps();
                //lmono1->print();
                oper->r[pair].print();
                throw "error in test";
            }
        }

        long hash = oper->hash();
        if (hash != lastHash) {
            if (lastHash) {
                hashDiffs = true;
            }
            lastHash = hash;
        }

        /*if (i == 5000) {
            d.mono1->r[PAIRS-1].print();
            oper->r[PAIRS-1].print();
        }*/
    }
    if (!hashDiffs /*&& (width > 1 || height > 1)*/) {
        cout << "ERROR constant hash " << width << "x" << height << endl;
        //throw "error in test";
    }
    return true;
}

template<class T>bool test1(std::string descr, T* (*create)(TestData<1, uint16_t> &data), const int width, const int height) {
    cout << descr << endl;

    TestData<1, uint16_t> d;
    std::string dataA[] = {
        "2221002020222",
        "0201111111111",
        "2222222222111",
        "1100010212112",
        "0001001010100",
        "0000021102222",
        "0010100200200",
        "0001021222222",
        "0010100200222",
        "0000000000001"
    };
    d.img1 = (Source<1, Image<uint16_t> >*) text2source(10, dataA);
    std::string dataB[] = {
        "0100101000001",
        "0101112111101",
        "0011112222111",
        "0020200200200",
        "1000010001001",
        "1001001000101",
        "1001100020020",
        "0002020200020",
        "0101000010001",
        "1020022022200"
    };
    d.img2 = (Source<1, Image<uint16_t> >*) text2source(10, dataB);
    Col *col1 = memory.allocate<Col>();
    col1->v = 4;
    d.c1 = memory.allocate<Source<1, Col> >();
    d.c1->setAllData(col1);
    Col *col2 = memory.allocate<Col>();
    col2->v = 2;
    d.c2 = memory.allocate<Source<1, Col> >();
    d.c2->setAllData(col2);
    Rect *r = memory.allocate<Rect>();
    r -> x1 = 2;
    r -> x2 = 5;
    r -> y1 = 3;
    r -> y2 = 8;
    d.r1 = memory.allocate<Source<1, Rect> >();
    d.r1->setAllData(r);
    Rect *r2 = memory.allocate<Rect>();
    r2 -> x1 = 1;
    r2 -> x2 = 10;
    r2 -> y1 = 6;
    r2 -> y2 = 15;
    d.r2 = memory.allocate<Source<1, Rect> >();
    d.r2->setAllData(r2);
    d.mono1 = memory.allocate<NotBackground<1, test_t> >();
    ((NotBackground<1, test_t>*)d.mono1)->setData(d.img2);
    d.mono2 = memory.allocate<NotBackground<1, test_t> >();
    ((NotBackground<1, test_t>*)d.mono2)->setData(d.img1);
    d.n1 = memory.allocate<Source<1, Num> >();
    Num *ln1 = memory.allocate<Num>();
    ln1->v = 1;
    d.n1->setAllData(ln1);
    d.n2 = memory.allocate<Source<1, Num> >();
    Num *ln2 = memory.allocate<Num>();
    ln2->v = 2;
    d.n2->setAllData(ln2);
    d.n3 = memory.allocate<Source<1, Num> >();
    Num *ln3 = memory.allocate<Num>();
    ln3->v = 3;
    d.n3->setAllData(ln3);
    Pos *lpos1 = randomPos<1>(width, height);
    d.p1 = memory.allocate<Source<1, Pos> >();
    d.p1->setAllData(lpos1);
    Pos *lpos2 = randomPos<1>(width, height);
    d.p2 = memory.allocate<Source<1, Pos> >();
    d.p2->setAllData(lpos2);
    Rect* lr1 = randomRect<1>(width, height);
    d.r1 = memory.allocate<Source<1, Rect> >();
    d.r1->setAllData(lr1);
    Rect* lr2 = randomRect<1>(width, height);
    d.r2 = memory.allocate<Source<1, Rect> >();
    d.r2->setAllData(lr2);

    T* oper = create(d);
    oper->Transform::recalcWithAncestors(0);
    oper->r[0].print();
    if (!oper->r[0].verify()) {
        cout << "ERROR " << endl;
        throw "error in test";
    }
    return true;
}

#define TEST(Oper) test<PAIRS, Oper<PAIRS, R>, R>(#Oper, Oper<PAIRS, R>::create, width, height);
//#define TEST(Oper) test1<Oper<1, uint16_t> >(#Oper, Oper<1, uint16_t>::create, width, height);
#define TEST_FIG(Oper) {\
        cout << #Oper << endl; \
        Oper<PAIRS, R> *oper = memory.allocate<Oper<PAIRS, R> >(); \
        oper->verify(); \
    }

template<int PAIRS, typename R> void testAll(int width, const int height) {
    cout << endl << endl << "Tests for " << width << "x" << height <<
        " pairs " << PAIRS << " size " << (sizeof(R) << 3) << endl;
    TEST(OverlayImage)
    TEST(OverlayMono)
    TEST(OverlayOriginalColor)
    TEST(CopyRectImage)
    TEST(CropImage)
    TEST(ColorChannel)
    TEST(ReplaceColor)
    TEST(ReplaceColorMono)
    TEST(NotBackground)
    TEST(AndMono)
    TEST(AndNotMono)
    TEST(OrMono)
    TEST(XorMono)
    TEST(Negative)
    TEST(Dilation)
    TEST(Dilation2)
    TEST(Erosion)
    TEST(HorizontalFlip)
    TEST(VerticalFlip)
    TEST(RotateLeft)
    TEST(RotateRight)
    TEST(Rotate180)
    TEST(CycleDown)
    TEST(CycleUp)
    TEST(CycleLeft)
    TEST(CycleRight)
    TEST(MoveDown)
    TEST(MoveUp)
    TEST(MoveLeft)
    TEST(MoveRight)
    TEST(MoveDownEnlarge)
    TEST(MoveRightEnlarge)
    TEST(LineDown)
    TEST(LineRightDown)
    TEST(IsolatedHV)
    TEST(Isolated)
    TEST(BaloonsUp)
    TEST(FindSquare3x3)
    TEST(FindEmptySquare3x3)
    TEST(FindDiamond3x3)
    TEST(FindCross3x3)
    TEST(FindSkew3x3)
    TEST(CompleteSquare2x2)
    TEST(BoundsWhite)
    TEST(CountWhite)
    TEST(TrimBlack)
    TEST(ConstImage)
    TEST(BlackMono)
    TEST(WhiteMono)
    TEST(StripesH)
    TEST(StripesV)
    TEST(MonoToImageOriginalColor)
    TEST(MonoToImage)
    TEST(BoundsImage)
    TEST(BoundsMono)
    TEST(OriginalColor)
    TEST(RectWidth)
    TEST(RectHeight)
    TEST(RectX1)
    TEST(RectY1)
    TEST(RectX2)
    TEST(RectY2)
    TEST(RectX2M1)
    TEST(RectY2M1)
    TEST(CornerTL)
    TEST(CornerTR)
    TEST(CornerBL)
    TEST(CornerBR)
    TEST(RectCenter)
    TEST(Minus)
    TEST(Plus)
    TEST(Divide)
    TEST(Reminder)
    TEST(Multiply)
    TEST(Min)
    TEST(Max)
    TEST(Divisible)
    TEST(Greater)
    TEST(Smaller)
    TEST(SmallerOrEquals)
    TEST(GreaterOrEquals)
    TEST(Equals)
    TEST(NotEquals)
    TEST(EqualsCol)
    TEST(NotEqualsCol)
    TEST(Not)
    TEST(Or)
    TEST(And)
    TEST(AndNot)
    TEST(Xor)
    TEST(DivideW)
    TEST(DivideH)
    TEST(MostPopularColor)
    TEST(SecondPopularColor)
    TEST(ThirdPopularColor)
    TEST(JoinHorizontal)
    TEST(JoinVertical)
    TEST(JoinHorizontal2)
    TEST(JoinVertical2)
    TEST(LineHorizontal)
    TEST(LineVertical)
    TEST(FloodFillPos)
    TEST(FloodFillBorder)
    TEST(FloodFillWhite)
    TEST(StampMono)
    TEST(FractalMonoMono)
    TEST(FractalImageMono)
    TEST(EnlargeRectByOne)
    TEST(ShrinkRectByOne)
    TEST(RectPosPos)
    TEST(PosXY)
    TEST(PosX)
    TEST(PosY)
    TEST(GetColorAt)
    TEST(CropMono)
    TEST_FIG(Square3x3)
    TEST_FIG(EmptySquare3x3)
    TEST_FIG(Diamond3x3)
    TEST_FIG(Cross3x3)
    TEST_FIG(Skew3x3)
    TEST_FIG(Corners3x3)
    TEST_FIG(Horizontal3x3)
    TEST_FIG(Vertical3x3)
    TEST(FindShapesMono)
    TEST(FindShapesMono2)
    TEST(FindRectsMono)
    TEST(ColorsAsMonoList)
    TEST(PickLargestMono)
    TEST(PickSmallestMono)
    TEST(PickWhitestMono)
    TEST(PickLeftMono)
    TEST(PickRightMono)
    TEST(PickTopMono)
    TEST(PickBottomMono)
    TEST(MonoListSize)
    TEST(MonoListToRectList)
    TEST(RectListSize)
    TEST(PickLargestRect)
    TEST(PickSmallestRect)
    TEST(PickLeftRect)
    TEST(PickRightRect)
    TEST(PickTopRect)
    TEST(PickBottomRect)
    TEST(KeepSquaresRect)
    TEST(KeepNotPointsRect)
    TEST(KeepHorizontalLinesRect)
    TEST(KeepVerticalLinesRect)
    TEST(InflateRects)
    TEST(ImageDifference)
    TEST(CarpetPatching)
    TEST(FindImage)
    TEST(IfElseNum)
    TEST(IfElseCol)
    TEST(IfElseMono)
    TEST(IfElseImage)
    memory.clear();
}

void test2() {
    /*std::string dataA[] = {"2201002020222", "0201111111111", "2222222222222"};
    Transform * a = text2source(3, dataA);
    std::string dataB[] = {"0100101000001", "0101112111101", "0011112222111"};
    Transform * b = text2source(3, dataB);*/

    std::string dataA[] = {
        "2221002020222", 
        "0201111111111", 
        "2222222222111",
        "1100010212112",
        "0001001010100",
        "0000021102222",
        "0010100200200",
        "0001021222222",
        "0010100200222",
        "0000000000001"
    };
    TransformTempl<1, Image<uint16_t> > * a = (TransformTempl<1, Image<uint16_t> >*) text2source(10, dataA);
    a->print(0);
    std::string dataB[] = {
        "0100101000001", 
        "0101112111101", 
        "0011112222111",
        "0020200200200",
        "1000010001001",
        "1001001000101",
        "1001100020020",
        "0002020200020",
        "0101000010001",
        "1020022022200"
    };

    TransformTempl<1, Image<uint16_t> > * b = (TransformTempl<1, Image<uint16_t> >*) text2source(10, dataB);
    Col *col1 = memory.allocate<Col>();
    col1->v = 4;
    Source<1, Col> * sc1 = memory.allocate<Source<1, Col> >();
    sc1->setData(0, col1);
    Col *col2 = memory.allocate<Col>();
    col2->v = 2;
    Source<1, Col> * sc2 = memory.allocate<Source<1, Col> >();
    sc2->setData(0, col2);
    Rect *r = memory.allocate<Rect>();
    r -> x1 = 2;
    r -> x2 = 5;
    r -> y1 = 3;
    r -> y2 = 8;
    Source<1, Rect> * sr = memory.allocate<Source<1, Rect> >();
    sr->setData(0, r);
    Rect *r2 = memory.allocate<Rect>();
    r2 -> x1 = 1;
    r2 -> x2 = 10;
    r2 -> y1 = 6;
    r2 -> y2 = 15;
    Source<1, Rect> * sr2 = memory.allocate<Source<1, Rect> >();
    sr2->setData(0, r2);

    b->print(0);

    /*ConstImage<1, test_t> *con = memory.allocate<ConstImage<1, test_t> >();
    con->setData(sr2, sc1);
    con->recalc(0);
    con->print(0);
    CopyRectImage<1, test_t> *copy = memory.allocate<CopyRectImage<1, test_t> >();
    copy->setData(a, con, sr);
    copy->Transform::recalcWithAncestors(0);
    sr->r[0].print();
    copy->print(0);

    OverlayImage<1, test_t> *over = memory.allocate<OverlayImage<1, test_t> >();
    b->print(0);
    over->setData(a, b);
    for (int n = 0; n < 100000000; n++) {
        over->recalc(0);
    }
    cout << "over" << endl;
    over->print(0);
    //over->r[0].printBitmaps();

    //cout << "a1" << endl;
    ReplaceColor<1, test_t> *repl = memory.allocate<ReplaceColor<1, test_t> >();
    repl->setData(a, sc2, sc1);
    for (int n = 0; n < 100000000; n++) {
        repl->recalc(0);
    }
    cout << "repl" << endl;
    repl->print(0);
    //repl->r[0].printBitmaps();
    */

    //ColorChannel<test_t> * pick = memory.allocte<ColorChannel<test_t> >();
    //pick->setData(a, sc1);
    NotBackground<1, test_t> * pick = memory.allocate<NotBackground<1, test_t> >();
    cout << "pick" << endl;
    pick->setData(a);
    /*IsolatedHV<1, test_t> * erosion = memory.allocate<IsolatedHV<1, test_t> >();
    erosion->setData(pick);
    erosion->Transform::recalcWithAncestors(0);
    erosion->print(0);
    for (int n = 0; n < 100000000; n++) {
        erosion->recalc(0);
    }

    typedef TrimBlack<1, test_t> InTest;
    InTest * neg = memory.allocate<InTest>();
    neg->setData(erosion);
    neg->Transform::recalcWithAncestors(0);
    for (int n = 0; n < 100000000; n++) {
        neg->recalc(0);
    }*/
    /*neg->print(0);

    (memory.allocate<Square3x3<1, test_t> >())->print(0);
    (memory.allocate<EmptySquare3x3<1, test_t> >())->print(0);
    (memory.allocate<Diamond3x3<1, test_t> >())->print(0);
    (memory.allocate<Cross3x3<1, test_t> >())->print(0);
    (memory.allocate<Skew3x3<1, test_t> >())->print(0);
    (memory.allocate<Corners3x3<1, test_t> >())->print(0);
    (memory.allocate<Horizontal3x3<1, test_t> >())->print(0);
    (memory.allocate<Vertical3x3<1, test_t> >())->print(0);*/

    FindShapesMono<1, test_t> * shapes = memory.allocate<FindShapesMono<1, test_t> >();
    pick->recalc(0);
    pick->print(0);
    shapes->setData(pick);
    shapes->Transform::recalcWithAncestors(0);
    shapes->print(0);

    cout << 2 << endl;
    FindShapesMono2<1, test_t> * shapes2 = memory.allocate<FindShapesMono2<1, test_t> >();
    pick->recalc(0);
    pick->print(0);
    shapes2->setData(pick);
    shapes2->Transform::recalcWithAncestors(0);
    shapes2->print(0);

    memory.clear();
}

void test3() {
    /*std::string dataA[] = {"2201002020222", "0201111111111", "2222222222222"};
    Transform * a = text2source(3, dataA);
    std::string dataB[] = {"0100101000001", "0101112111101", "0011112222111"};
    Transform * b = text2source(3, dataB);*/

    std::string dataA[] = {
        "1000000000000",
        "0000000000000",
        "0000000000000",
        "0000000100000",
        "0000000000000",
        "1000000000010",
        "0010000000000",
        "0000000000000",
        "0000000000000",
        "0000000000001"
    };
    Source<1, Image<uint64_t> > *ai = memory.allocate<Source<1, Image<uint64_t> > >();
    ai->setData(0, text2image<uint64_t> (10, 10, dataA));
    NotBackground<1, uint64_t> * a = memory.allocate<NotBackground<1, uint64_t> >();
    a->setData(ai);
    a->recalc(0);
    a->print(0);

    std::string dataB[] = {
        "00000",
        "01200",
        "00100",
        "03010",
        "00000",
    };
    Source<1, Image<uint64_t> > *bi = memory.allocate<Source<1, Image<uint64_t> > >();
    bi->setData(0, text2image<uint64_t> (5, 5, dataB));
    NotBackground<1, uint64_t> * b = memory.allocate<NotBackground<1, uint64_t> >();
    b->setData(bi);
    b->recalc(0);
    b->print(0);

    FractalImageMono<1, uint64_t> * r = memory.allocate<FractalImageMono<1, uint64_t> >();
    r->setData(bi, b);
    r->Transform::recalcWithAncestors(0);
    r->print(0);
}

void test4() {
    std::string dataA[] = {
        "0000000001000",
        "0000000000000",
        "0000000000000",
        "0001000001000",
        "0000000000000",
        "0000000000000",
        "0000000000000",
        "0000000000000",
        "0000001000000",
        "0000000000010"
    };
    Source<1, Image<uint64_t> > *ai = memory.allocate<Source<1, Image<uint64_t> > >();
    ai->setData(0, text2image<uint64_t> (13, 10, dataA));
    NotBackground<1, uint64_t> * a = memory.allocate<NotBackground<1, uint64_t> >();
    a->setData(ai);
    a->recalc(0);
    a->print(0);

    std::string dataB[] = {
        "0001000000000",
        "0000000000000",
        "0000001000000",
        "0000000000001",
        "0000000000000",
        "0000000000000",
        "0000000000000",
        "0001000001000",
        "0000000000000",
        "0001000000000"
    };
    Source<1, Image<uint64_t> > *bi = memory.allocate<Source<1, Image<uint64_t> > >();
    bi->setData(0, text2image<uint64_t> (13, 10, dataB));
    NotBackground<1, uint64_t> * b = memory.allocate<NotBackground<1, uint64_t> >();
    b->setData(bi);
    b->recalc(0);
    b->print(0);

    JoinHorizontal2<1, uint64_t> * r = memory.allocate<JoinHorizontal2<1, uint64_t> >();
    r->setData(a, b);
    r->Transform::recalcWithAncestors(0);
    r->print(0);

    JoinVertical2<1, uint64_t> * r2 = memory.allocate<JoinVertical2<1, uint64_t> >();
    r2->setData(a, b);
    r2->Transform::recalcWithAncestors(0);
    r2->print(0);

}

struct JsonNode {
    virtual void print(std::string indent = "") const=0;

    virtual int getMaxSize() const=0;

    virtual std::vector<JsonNode*> &getChildren()=0;

    virtual ~JsonNode() {
    }
};

struct JsonArray: public JsonNode {
    std::vector<JsonNode*> children;

    virtual void print(std::string indent = "") const {
        cout << endl << indent << '[';
        std::string indent2 = indent + '.';
        cout << indent2;
        for (int i = 0; i < children.size(); i++) {
            children[i]->print(indent2);
        }
        cout << ']';
    }

    virtual int getMaxSize() const {
        int maxSize = children.size();
        for (int i = 0; i < children.size(); i++) {
            int size = children[i]->getMaxSize();
            if (size > maxSize) {
                maxSize = size;
            }
        }
        return maxSize;
    }

    virtual std::vector<JsonNode*> &getChildren() {
        return children;
    }

    virtual ~JsonArray() {
        for (int i = 0; i < children.size(); i++) {
            delete children[i];
        }
    }
};

struct JsonValue: public JsonNode {
    col_t pixel;

    virtual void print(std::string indent = "") const {
        cout << (int)pixel << ' ';
    }

    virtual std::vector<JsonNode*> &getChildren() {
        static std::vector<JsonNode*> empty;
        return empty;
    }

    virtual int getMaxSize() const {
        return 0;
    }
};

template<class T> class Queue {
public:
    T* first;
    T* last;
    T* firstInGeneration;
    T* lastInGeneration;
    #ifdef DEBUG
        int size;
    #endif

    Queue():
        first(NULL),
        last(NULL),
        firstInGeneration(NULL),
        lastInGeneration(NULL) {
        #ifdef DEBUG
            size = 0;
        #endif
    }

    void add(T* item) {
        if (last) {
            last->next = item;
            last = item;
        } else {
            first = last = item;
        }
        item->next = NULL;
        #ifdef DEBUG
            size++;
        #endif
    }

    void newGeneration() {
        firstInGeneration = lastInGeneration ? lastInGeneration -> next : first;
        lastInGeneration = last;
    }
};

class Task {
public:
    bool wasSolved;
    std::string bestOutputString;

    Task():
        wasSolved(false) {
    }

    virtual bool isSmall() const=0;

    virtual std::string getOutputString(
        const std::string* rulesSolution = NULL,
        const std::string* automataSolution = NULL,
        const std::string* pastSolution = NULL) const=0;

    virtual bool solve(
        int64_t maxTime = CLOCKS_PER_SEC * (int64_t)20,
        const std::string* rulesSolution = NULL,
        const std::string* automataSolution = NULL,
        const std::string* pastSolution = NULL
    )=0;

    virtual bool solveByRules()=0;

    virtual bool solveByAutomata()=0;

    virtual bool confirmSolution() const=0;

    virtual void print() const=0;

    virtual void printTaskStats(int result) const=0;

    virtual std::string* getOutputStringArray() const=0;

    virtual void clearSolution()=0;

    virtual ~Task() {
    }
};

#define forEach(V, var, queue) \
    bool var##_new = queue->first == queue->firstInGeneration; \
    for (TransformTempl<PAIRS, V>* var = queue->first; \
        var && var != queue->lastInGeneration->next; \
        (var = var->next), \
          (var##_new |= (var == queue->firstInGeneration)), \
          checkTime())

#define forAll(V, var, queue) \
    const TransformTempl<PAIRS, V>* var##_last = queue->last; \
    for (TransformTempl<PAIRS, V>* var = queue->first; \
        var && var != var##_last->next; \
        (var = var->next), \
        checkTime())

#ifdef DEBUG
    #define saveStat1(Type) this->statistics[#Type].all++;
    #define saveStat2(Type) else { \
        this->statistics[#Type].added++; \
        if (memory.getObjectsNum() % 100000 == 0) { \
            printQueues(); \
        } \
    };
#else
    #define saveStat1(Type);
    #define saveStat2(Type);
#endif

void saveDeb(const char* str) {
    FILE *f = fopen("debug.txt", "wt");
    fprintf(f, "%s", str);
    fclose(f);
}

#define newObject(Type, queue, V, ...) { /*saveDeb(#Type);*/ \
            checkTime(); /*cout << #Type << endl;*/ \
            const MemState save = memory.save(); \
            Type<PAIRS, R> *obj = memory.allocate<Type<PAIRS, R> >(); \
            obj->setData(__VA_ARGS__); \
            saveStat1(Type)\
            if (!obj->isReasonable() || addObject<V>(queue, obj) != obj) { \
                memory.restore(save); \
            }\
            saveStat2(Type); /*saveDeb(#Type " ok");*/\
        }
#define newObjectSol(Type, queue, V, ...) { /*saveDeb(#Type);*/ \
            checkTime(); /*cout << #Type << endl;*/ \
            const MemState save = memory.save(); \
            Type<PAIRS, R> *obj = memory.allocate<Type<PAIRS, R> >(); \
            obj->setData(__VA_ARGS__); \
            saveStat1(Type)\
            if (!obj->isReasonable() || !obj->couldBeSolution(output) || addObject<V>(queue, obj) != obj) { \
                memory.restore(save); \
            }\
            saveStat2(Type); /*saveDeb(#Type " ok");*/ \
        }
#define newObject2(obj, Type, queue, V, ...) \
        TransformTempl<PAIRS, V> *obj;\
        { /*saveDeb(#Type);*/\
            checkTime(); /*cout << #Type << endl;*/ \
            const MemState save = memory.save(); \
            Type<PAIRS, R>* obj2 = memory.allocate<Type<PAIRS, R> >(); \
            obj2->setData(__VA_ARGS__); \
            saveStat1(Type)\
            TransformTempl<PAIRS, V> *obj3 = addObject<V>(queue, obj2); \
            obj = obj2;\
            if (obj3 != obj2) { \
                memory.restore(save); \
                obj = obj3;\
            }\
            saveStat2(Type); /*saveDeb(#Type " ok");*/ \
        }
#define newObject3(obj, Type, queue, V, ...) \
    newObject2(obj, Type, queue, V, __VA_ARGS__);\
    if (obj == NULL) {\
        cout << "ERROR Null object " #Type " " #obj; \
        throw "Null object " #Type " " #obj; \
    };

class NeedFullPicture {
};

template<int PAIRS, typename R> class TaskParameterized: public Task {
public:
    std::string id;
    Image<R>** inputImages;
    Image<R>** outputImages;
    int inputSize;
    Source<PAIRS, Image<R> >* input;
    Source<PAIRS, Image<R> >* output;
    int testSize;
    Image<R>** testInput;
    Image<R>* foundSolution;
    Image<R>** testOutput;

    Source<PAIRS, Num> * nums[11];

    HashSet *set;
    Queue<TransformTempl<PAIRS, Bool> > *boolQueue;
    Queue<TransformTempl<PAIRS, Num> > *numQueue;
    Queue<TransformTempl<PAIRS, Col> > *colQueue;
    Queue<TransformTempl<PAIRS, Pos> > *posQueue;
    Queue<TransformTempl<PAIRS, Rect> > *rectQueue;
    Queue<TransformTempl<PAIRS, Mono<R> > > *monoQueue;
    Queue<TransformTempl<PAIRS, Image<R> > > *imageQueue;
    Queue<TransformTempl<PAIRS, MonoList<R> > > *monoListQueue;
    Queue<TransformTempl<PAIRS, RectList > > *rectListQueue;

    int64_t end;

    #ifdef DEBUG
        std::map<std::string, Counter> statistics;
    #endif

    void checkTime() {
        static int32_t counter = 10000;
        if ((--counter) <= 0) {
            counter = 10000;
            if (clock() > end) {
                throw "End of time";
            }
        }
    }

    virtual void clearSolution() {
        foundSolution = NULL;
    }


    virtual ~TaskParameterized() {
        #ifdef DEBUG
            statistics.clear();
        #endif
    }

    Image<R>* readImage(std::vector<JsonNode*> &json) const {
        const int height = json.size();
        const int width = height > 0 ? json[0]->getChildren().size() : 0;

        bool present[COLORS] = {false};
        for (int y = 0; y < height; y++) {
            const std::vector<JsonNode*>& row = json[y]->getChildren();
            for (int x = 0; x < width; x++) {
                int c = ((JsonValue*)row[x])->pixel;
                present[c] = true;
            }
        }
        Image<R> *img = memory.allocate<Image<R> >();
        img->prepare(width, height);

        R* bitmaps[COLORS];
        uint16_t colors = 0;
        uint16_t mask = 1;
        for (int c = 0; c < COLORS; c++) {
            if (present[c]) {
                bitmaps[c] = memory.allocate<R>(height);
                memset(bitmaps[c], 0, height * sizeof(R));
                colors |= mask;
            }

            mask <<= 1;
        }
        img->colors = colors;

        for (int y = 0; y < height; y++) {
            const std::vector<JsonNode*>& row = json[y]->getChildren();
            R mask2 = 1;
            for (int x = 0; x < width; x++) {
                int c = ((JsonValue*)row[x])->pixel;
                bitmaps[c][y] |= mask2;
                mask2 <<= 1;
            }
        }

        img->verify();
        return img;
    }

    Image<R>** readImages(std::vector<JsonNode*> &json, int version) const {
        Image<R>** images = memory.allocate<Image<R>*>(json.size());
        for (int i = 0; i < json.size(); i++) {
            images[i] = readImage(json[i]->getChildren()[version]->getChildren());
        }
        return images;
    }

    Source<PAIRS, Image<R> >* makeSource(Image<R>** images) const {
        Source<PAIRS, Image<R> > *source = memory.allocate<Source<PAIRS, Image<R> > >();
        for (int i = 0; i < PAIRS; i++) {
            source->r[i] = *images[i];
        }
        return source;
    }

    TaskParameterized<PAIRS, R>(std::string id, JsonArray* json, bool loadSolutions) {
        this->id = id;
        // json->print();
        inputSize = json->getChildren()[0]->getChildren()[0]->getChildren().size();
        inputImages = readImages(json->getChildren()[0]->getChildren()[0]->getChildren(), 0);
        input = makeSource(inputImages);
        outputImages = readImages(json->getChildren()[0]->getChildren()[0]->getChildren(), 1);
        output = makeSource(outputImages);
        testSize = json->getChildren()[0]->getChildren()[1]->getChildren().size();
        testInput = readImages(json->getChildren()[0]->getChildren()[1]->getChildren(), 0);
        foundSolution = NULL;
        if (loadSolutions && json->getChildren()[0]->getChildren()[1]->getChildren()[0]->getChildren().size() > 1) {
            testOutput = readImages(json->getChildren()[0]->getChildren()[1]->getChildren(), 1);
        } else {
            testOutput = NULL;
        }
    }

    virtual bool isSmall() const {
        return
            (int)inputImages[0]->width <= 15 &&
            (int)inputImages[0]->height <= 15 &&
            (int)outputImages[0]->width <= 13 &&
            (int)outputImages[0]->height <= 16 &&
            (int)colorTables.count[inputImages[0]->colors] <= 6
        ;
    }

    template<class T>TransformTempl<PAIRS, T>* addObject(Queue<TransformTempl<PAIRS, T> >* queue, TransformTempl<PAIRS, T> *obj) {
        obj->recalcAll();
        TransformTempl<PAIRS, T>* obj2 = set->addIfAbsent<TransformTempl<PAIRS, T> >(obj);
        if (obj2 != obj) {
            return obj2;
        }
        #ifdef DEBUG
            if (!obj->verify()) {
                cout << "ERROR for object " << typeid(*obj).name() << endl;
                for (int pair = 0; pair < PAIRS; pair++) {
                    cout << "Pair " << pair << endl;
                    obj->print(pair);
                }
                throw "error";
            }
        #endif

        queue->add(obj);
        //obj->print(0);
        /*cout << "hash " << obj->hash() << endl;
        for (int pair = 0; pair < PAIRS; pair++) {
            cout << "Pair " << pair << endl;
            obj->print(pair);
        }
        cout << endl;*/

        return obj;
    }

    uint16_t getUsedColors() const {
        uint16_t colors = 1;
        for (int pair = 0; pair < PAIRS; pair++) {
            colors |= input->r[pair].colors;
            colors |= output->r[pair].colors;
        }
        for (int i = 0; i < testSize; i++) {
            colors |= testInput[i]->colors;
        }
        return colors;
    }

    template<class T, typename V> Source<PAIRS, T>* addConstant(Queue<TransformTempl<PAIRS, T> > *queue, V value) {
        T* b1 = memory.allocate<T>();
        b1->v = value;
        Source<PAIRS, T>* b2 = memory.allocate<Source<PAIRS, T> >();
        b2->setAllData(b1);
        if (queue) {
            addObject<T>(queue, b2);
        }
        return b2;
    }

    #define addMonoTransformer(T) {\
            T<PAIRS, R>* mono = memory.allocate<T<PAIRS, R> >();\
            mono->setTarget(goal);\
            set->addGoal(mono); \
        }

    void addMonoGoal(PartialGoalParam<PAIRS, R, Mono<R> >* goal) {
        set->addGoal(goal);

        addMonoTransformer(NegativeGoal);
        addMonoTransformer(HorizontalFlipGoal);
        addMonoTransformer(VerticalFlipGoal);
        addMonoTransformer(RotateLeftGoal);
        addMonoTransformer(RotateRightGoal);
        addMonoTransformer(Rotate180Goal);
        addMonoTransformer(CycleDownGoal);
        addMonoTransformer(CycleUpGoal);
        addMonoTransformer(CycleLeftGoal);
        addMonoTransformer(CycleRightGoal);
    }

    bool isColorEverywhereDefined(TransformTempl<PAIRS, Col>* obj) {
        if (!obj) {
            return false;
        }
        for (int pair = 0; pair < PAIRS; pair++) {
            if (obj->r[pair].v <= 0) {
                return false;
            }
        }
        return true;
    }

    void addMonoListDerivatives(TransformTempl<PAIRS, MonoList<R> >* list) {
        newObject(MonoListSize, numQueue, Num, list);
        newObject(MonoListToRectList, rectListQueue, RectList, list);
        newObject(PickLargestMono, monoQueue, Mono<R>, list);
        newObject(PickWhitestMono, monoQueue, Mono<R>, list);
        newObject(PickLeftMono, monoQueue, Mono<R>, list);
        newObject(PickRightMono, monoQueue, Mono<R>, list);
        newObject(PickTopMono, monoQueue, Mono<R>, list);
        newObject(PickBottomMono, monoQueue, Mono<R>, list);
        newObject(PickSmallestMono, monoQueue, Mono<R>, list);
    }

    uint16_t getCommonColors() const {
        uint16_t common = -1;
        for (int pair = 0; pair < inputSize; pair++) {
            common &= inputImages[pair]->colors;
        }
        for (int pair = 0; pair < testSize; pair++) {
            common &= testInput[pair]->colors;
        }
        return common;
    }

    void addConstants() {
        //memory.print();
        ColorChannelCombiner<PAIRS, R> *combiner = memory.allocate<ColorChannelCombiner<PAIRS, R> >();
        combiner->setGoal(output);
        set->addGoal(combiner);

        addObject<Image<R> >(imageQueue, input);

        for (num_t n = 0; n <= 10; n++) {
            nums[n] = addConstant<Num, num_t>(NULL, n);
        }
        newObject3(bounds, BoundsImage, rectQueue, Rect, input);
        newObject3(width, RectWidth, numQueue, Num, bounds);
        newObject3(height, RectHeight, numQueue, Num, bounds);
        newObject3(width1, Minus, numQueue, Num, width, nums[1]);
        newObject3(height1, Minus, numQueue, Num, height, nums[1]);
        newObject(BlackMono, monoQueue, Mono<R>, bounds);
        newObject(WhiteMono, monoQueue, Mono<R>, bounds);

        for (num_t n = 0; n <= 10; n++) {
            addObject<Num>(numQueue, nums[n]);
        }

        addConstant<Bool, bool>(boolQueue, false);
        addConstant<Bool, bool>(boolQueue, true);

        for (num_t a = 2; a <= 10; a++) {
            for (num_t b = 0; b < a; b++) {
                newObject(DivideW, rectQueue, Rect, bounds, nums[a], nums[b]);
                newObject(DivideH, rectQueue, Rect, bounds, nums[a], nums[b]);
            }
        }

        /*for (num_t a = 1; a <= 5; a++) {
            for (num_t b = 1; b <= 5; b++) {
                Rect rect;
                rect.x1 = 0;
                rect.y1 = 0;
                rect.x2 = a;
                rect.y2 = b;
                Source<PAIRS, Rect>* src = memory.allocate<Source<PAIRS, Rect> >();
                src->setAllData(&rect);
                newObject(BlackMono, monoQueue, Mono<R>, src);
                newObject(WhiteMono, monoQueue, Mono<R>, src);
            }
        }*/

        newObject3(pos0_0, PosXY, posQueue, Pos, nums[0], nums[0]);
        //newObject3(posW_H, PosXY, posQueue, Pos, width, height);
        newObject3(posW1_H1, PosXY, posQueue, Pos, width1, height1);
        //newObject3(posW_0, PosXY, posQueue, Pos, width, nums[0]);
        //newObject3(pos0_H, PosXY, posQueue, Pos, nums[0], height);
        //newObject3(pos1_0, PosXY, posQueue, Pos, nums[1], nums[0]);
        newObject3(posW1_0, PosXY, posQueue, Pos, width1, nums[0]);
        //newObject3(posW_1, PosXY, posQueue, Pos, width, nums[1]);
        //newObject3(posW1_1, PosXY, posQueue, Pos, width1, nums[1]);
        //newObject3(posW_H1, PosXY, posQueue, Pos, width, height1);
        //newObject3(posW1_H, PosXY, posQueue, Pos, width1, height);
        //newObject3(pos1_H, PosXY, posQueue, Pos, nums[1], height);
        //newObject3(pos1_H1, PosXY, posQueue, Pos, nums[1], height1);
        newObject3(pos0_H1, PosXY, posQueue, Pos, nums[0], height1);
        //newObject3(pos0_1, PosXY, posQueue, Pos, nums[0], nums[1]);

        newObject(RectPosPos, rectQueue, Rect, pos0_0, posW1_0);
        newObject(RectPosPos, rectQueue, Rect, posW1_0, posW1_H1);
        newObject(RectPosPos, rectQueue, Rect, pos0_H1, posW1_H1);
        newObject(RectPosPos, rectQueue, Rect, pos0_0, pos0_H1);

        uint16_t common = getCommonColors();

        MostPopularColor<PAIRS, R> *mostPopularCol = memory.allocate<MostPopularColor<PAIRS, R> >();
        mostPopularCol->constColors = common;
        mostPopularCol->setData(input);
        mostPopularCol->recalcAll();
        addObject<Col>(colQueue, mostPopularCol);

        SecondPopularColor<PAIRS, R> *secondPopularCol = memory.allocate<SecondPopularColor<PAIRS, R> >();
        secondPopularCol->constColors = common;
        secondPopularCol->setData(input);
        secondPopularCol->recalcAll();
        addObject<Col>(colQueue, secondPopularCol);

        ThirdPopularColor<PAIRS, R> *thirdPopularCol = memory.allocate<ThirdPopularColor<PAIRS, R> >();
        thirdPopularCol->constColors = common;
        thirdPopularCol->setData(input);
        thirdPopularCol->recalcAll();
        addObject<Col>(colQueue, thirdPopularCol);

        combiner->setColors(mostPopularCol, secondPopularCol, thirdPopularCol);
        if (mostPopularCol) {
            newObject(ConstImage, imageQueue, Image<R>, bounds, mostPopularCol);
            newObject2(mostPopularChannel, ColorChannel, monoQueue, Mono<R>, input, mostPopularCol);
            newObject(TrimBlack, monoQueue, Mono<R>, mostPopularChannel);
            newObject(BoundsWhite, rectQueue, Rect, mostPopularChannel);

            if (isColorEverywhereDefined(mostPopularCol)) {
                ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                goal->setData(combiner, MOST_POPULAR_COLOR, MOST_POPULAR_COLOR, mostPopularCol);
                addMonoGoal(goal);
                for (col_t col = -1; col < COLORS; col++) {
                    ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                    goal->setData(combiner, col, MOST_POPULAR_COLOR, mostPopularCol);
                    addMonoGoal(goal);
                }
            }
        }
        if (secondPopularCol) {
            newObject(ConstImage, imageQueue, Image<R>, bounds, secondPopularCol);
            newObject2(secondPopularChannel, ColorChannel, monoQueue, Mono<R>, input, secondPopularCol);
            newObject(TrimBlack, monoQueue, Mono<R>, secondPopularChannel);
            newObject(BoundsWhite, rectQueue, Rect, secondPopularChannel);

            if (isColorEverywhereDefined(secondPopularCol)) {
                ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                goal->setData(combiner, SECOND_POPULAR_COLOR, SECOND_POPULAR_COLOR, secondPopularCol);
                addMonoGoal(goal);
                for (col_t col = -1; col < COLORS; col++) {
                    ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                    goal->setData(combiner, col, SECOND_POPULAR_COLOR, secondPopularCol);
                    addMonoGoal(goal);
                }
            }
        }
        if (thirdPopularCol) {
            newObject(ConstImage, imageQueue, Image<R>, bounds, thirdPopularCol);
            newObject2(thirdPopularChannel, ColorChannel, monoQueue, Mono<R>, input, thirdPopularCol);
            newObject(TrimBlack, monoQueue, Mono<R>, thirdPopularChannel);
            newObject(BoundsWhite, rectQueue, Rect, thirdPopularChannel);

            if (isColorEverywhereDefined(thirdPopularCol)) {
                ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                goal->setData(combiner, THIRD_POPULAR_COLOR, THIRD_POPULAR_COLOR, thirdPopularCol);
                addMonoGoal(goal);
                for (col_t col = -1; col < COLORS; col++) {
                    ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                    goal->setData(combiner, col, THIRD_POPULAR_COLOR, thirdPopularCol);
                    addMonoGoal(goal);
                }
            }
        }

        int outputWidth = output->r[0].width;
        int outputHeight = output->r[0].height;
        bool sameAsInput = true;
        bool fixedSize = true;
        for (int pair = 0; pair < PAIRS; pair++) {
            Image<R> *in = input->r + pair;
            Image<R> *out = output->r + pair;
            int width = out->width;
            int height = out->height;
            if (width != outputWidth && height != outputHeight) {
                fixedSize = false;
            }
            if (width != in->width || height != in->height) {
                sameAsInput = false;
            }
        }

        OverlayCombiner<PAIRS, R> *combiner2 = NULL;
        if (sameAsInput) {
            Source<PAIRS, Col> *col = addConstant<Col, col_t>(colQueue, 0);
            newObject2(empty, ConstImage, imageQueue, Image<R>, bounds, col);
            newObject(NotBackground, monoQueue, Mono<R>, empty);
            newObject2(carpet, CarpetPatching, imageQueue, Image<R>, input);
            newObject2(carpetDiff, ImageDifference, imageQueue, Image<R>, input, carpet);
            newObject2(carpetDiff2, NotBackground, monoQueue, Mono<R>, carpetDiff);
            newObject(BoundsWhite, rectQueue, Rect, carpetDiff2);

            MemState state = memory.save();
            combiner2 = memory.allocate<OverlayCombiner<PAIRS, R> >();
            if (combiner2->setData(mostPopularCol, secondPopularCol, thirdPopularCol, input, output)) {
                set->addGoal(combiner2);

                if (isColorEverywhereDefined(mostPopularCol)) {
                    ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                    goal->setData(combiner2, MOST_POPULAR_COLOR, MOST_POPULAR_COLOR, mostPopularCol);
                    addMonoGoal(goal);
                    for (col_t col = -1; col < COLORS; col++) {
                        ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                        goal->setData(combiner2, col, MOST_POPULAR_COLOR, mostPopularCol);
                        addMonoGoal(goal);
                    }
                }
                if (isColorEverywhereDefined(secondPopularCol)) {
                    ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                    goal->setData(combiner2, SECOND_POPULAR_COLOR, SECOND_POPULAR_COLOR, secondPopularCol);
                    addMonoGoal(goal);
                    for (col_t col = -1; col < COLORS; col++) {
                        ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                        goal->setData(combiner2, col, SECOND_POPULAR_COLOR, secondPopularCol);
                        addMonoGoal(goal);
                    }
                }
                if (isColorEverywhereDefined(thirdPopularCol)) {
                    ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                    goal->setData(combiner2, THIRD_POPULAR_COLOR, THIRD_POPULAR_COLOR, thirdPopularCol);
                    addMonoGoal(goal);
                    for (col_t col = -1; col < COLORS; col++) {
                        ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                        goal->setData(combiner2, col, THIRD_POPULAR_COLOR, thirdPopularCol);
                        addMonoGoal(goal);
                    }
                }
            } else {
                memory.restore(state);
                combiner2 = NULL;
            }
        }
        if (fixedSize) {
            Rect rect;
            rect.x1 = 0;
            rect.y1 = 0;
            rect.x2 = outputWidth;
            rect.y2 = outputHeight;
            Source<PAIRS, Rect> *source = memory.allocate<Source<PAIRS, Rect> >();
            source->setAllData(&rect);
            addObject<Rect>(rectQueue, source);
            Source<PAIRS, Col> *col = addConstant<Col, col_t>(colQueue, 0);
            newObject2(empty, ConstImage, imageQueue, Image<R>, source, col);
            newObject(NotBackground, monoQueue, Mono<R>, empty);
        } //TODO same diff, same div

        FindImage<PAIRS, R> *find = memory.allocate<FindImage<PAIRS, R> >();
        find->setData(input, output);
        if (find->isReasonable()) {
            find->recalcAll();

            bool found = true;
            for (int pair = 0; pair < PAIRS; pair++) {
                if (!find->r[pair].size) {
                    found = false;
                    break;
                }
            }
            if (found) {
                cout << "attempt CropCombiner" << endl;
                CropCombiner<PAIRS, R> *combiner3 = memory.allocate<CropCombiner<PAIRS, R> >();
                combiner3->setDataAndAddGoals(input, output, find, *set);
            }
        }

        uint16_t colors = getUsedColors();
        for (col_t c = 0; c < COLORS; c++) {
            if (colors & 1) {
                Source<PAIRS, Col> *col = addConstant<Col, col_t>(colQueue, c);
                newObject(ConstImage, imageQueue, Image<R>, bounds, col);
                newObject2(colorChannel, ColorChannel, monoQueue, Mono<R>, input, col);
                newObject(TrimBlack, monoQueue, Mono<R>, colorChannel);
                newObject(BoundsWhite, rectQueue, Rect, colorChannel);

                ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                goal->setData(combiner, c, c, col);
                addMonoGoal(goal);

                if (combiner2) {
                    ColorChannelGoal<PAIRS, R>* goal2 = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                    goal2->setData(combiner2, c, c, col);
                    addMonoGoal(goal2);
                }
                for (col_t col2 = -1; col2 < COLORS; col2++) {
                    if (col2 != c) {
                        ColorChannelGoal<PAIRS, R>* goal = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                        goal->setData(combiner, col2, c, col);
                        addMonoGoal(goal);

                        if (combiner2) {
                            ColorChannelGoal<PAIRS, R>* goal2 = memory.allocate<ColorChannelGoal<PAIRS, R> >();
                            goal2->setData(combiner2, col2, c, col);
                            addMonoGoal(goal2);
                        }
                    }
                }
            }
            colors >>= 1;
        }

        newObject(NotBackground, monoQueue, Mono<R>, input);

        newObject2(colorPlanes, ColorsAsMonoList, monoListQueue, MonoList<R>, input);
        addMonoListDerivatives(colorPlanes);

        forAll(Mono<R>, mono, monoQueue) {
            newObject2(shapes, FindShapesMono, monoListQueue, MonoList<R>, mono);
            addMonoListDerivatives(shapes);

            newObject2(shapes2, FindShapesMono2, monoListQueue, MonoList<R>, mono);
            addMonoListDerivatives(shapes2);

            newObject2(rects, FindRectsMono, rectListQueue, RectList, mono);
        }

        addObject(monoQueue, memory.allocate<Square3x3<PAIRS, R> >());
        addObject(monoQueue, memory.allocate<EmptySquare3x3<PAIRS, R> >());
        addObject(monoQueue, memory.allocate<Diamond3x3<PAIRS, R> >());
        addObject(monoQueue, memory.allocate<Cross3x3<PAIRS, R> >());
        addObject(monoQueue, memory.allocate<Skew3x3<PAIRS, R> >());
        addObject(monoQueue, memory.allocate<Corners3x3<PAIRS, R> >());
        addObject(monoQueue, memory.allocate<Horizontal3x3<PAIRS, R> >());
        addObject(monoQueue, memory.allocate<Vertical3x3<PAIRS, R> >());

        newObject2(stripesH, StripesH, monoQueue, Mono<R>, bounds, mostPopularCol);
        newObject2(stripesV, StripesV, monoQueue, Mono<R>, bounds, mostPopularCol);
        newObject2(chessboard, XorMono, monoQueue, Mono<R>, stripesH, stripesV);
        newObject(Negative, monoQueue, Mono<R>, stripesH);
        newObject(Negative, monoQueue, Mono<R>, stripesV);
        newObject(Negative, monoQueue, Mono<R>, chessboard);

        printQueues();
    }

    void generate() {
        checkTime();

        boolQueue->newGeneration();
        numQueue->newGeneration();
        colQueue->newGeneration();
        posQueue->newGeneration();
        rectQueue->newGeneration();
        monoQueue->newGeneration();
        imageQueue->newGeneration();
        monoListQueue->newGeneration();
        rectListQueue->newGeneration();

        forEach(Image<R>, img1, imageQueue) {
            if (img1_new) {
                newObject(NotBackground, monoQueue, Mono<R>, img1);
                newObject(BoundsImage, rectQueue, Rect, img1);
                newObject(MostPopularColor, colQueue, Col, img1);
                newObject(SecondPopularColor, colQueue, Col, img1);
                newObject(ThirdPopularColor, colQueue, Col, img1);
            }

            //forEach(Image<R>, img2, imageQueue) {
                //bool img12_new = img1_new || img2_new;
                /*if (img12_new) {
                    newObjectSol(OverlayImage, imageQueue, Image<R>, img1, img2);
                }*/

                // too many
                /*forEach(Rect, rect, rectQueue) {
                    if (img12_new || rect_new) {
                        newObjectSol(CopyRectImage, imageQueue, Image<R>, img1, img2, rect);
                    }
                }*/
            //}
            //forEach(Mono<R>, mono, monoQueue) {
                //bool img12_new = img1_new || mono_new;
                //if (img12_new) {
                    //newObjectSol(OverlayOriginalColor, imageQueue, Image<R>, img1, mono);
                    //newObjectSol(FractalImageMono, imageQueue, Image<R>, img1, mono);
                //}
                /*too many forEach(Col, col, colQueue) {
                    if (img12_new || col_new) {
                        newObjectSol(OverlayMono, imageQueue, Image<R>, img1, mono, col);
                    }
                }*/
            //}
            forEach(Col, col, colQueue) {
                if (img1_new || col_new) {
                    newObject(ColorChannel, monoQueue, Mono<R>, img1, col);
                }
                /*forEach(Col, col2, colQueue) {
                    if (img1_new || col_new || col2_new) {
                        newObjectSol(ReplaceColor, imageQueue, Image<R>, img1, col, col2);
                    }
                }*/
            }
            #ifndef SELECTED_ONLY
            forEach(Pos, pos, posQueue) {
                if (img1_new || pos_new) {
                    newObject(GetColorAt, colQueue, Col, img1, pos);
                }
            }
            #endif
        }
        forEach(Mono<R>, mono, monoQueue) {
            if (mono_new) {
                //newObjectSol(MonoToImageOriginalColor, imageQueue, Image<R>, mono);
                #ifndef SELECTED_ONLY
                newObject(OriginalColor, colQueue, Col, mono);//T
                #endif
                newObject(BoundsWhite, rectQueue, Rect, mono);//T
                newObject(BoundsMono, rectQueue, Rect, mono);
                #ifndef SELECTED_ONLY
                newObject(CountWhite, numQueue, Num, mono);
                #endif
                newObject(Negative, monoQueue, Mono<R>, mono);
                newObject(Dilation, monoQueue, Mono<R>, mono);
                newObject(Dilation2, monoQueue, Mono<R>, mono);
                newObject(Erosion, monoQueue, Mono<R>, mono);
                newObject(HorizontalFlip, monoQueue, Mono<R>, mono);
                newObject(VerticalFlip, monoQueue, Mono<R>, mono);
                newObject(RotateLeft, monoQueue, Mono<R>, mono);
                newObject(RotateRight, monoQueue, Mono<R>, mono);
                newObject(Rotate180, monoQueue, Mono<R>, mono);
                newObject(CycleDown, monoQueue, Mono<R>, mono);
                newObject(CycleUp, monoQueue, Mono<R>, mono);
                newObject(CycleLeft, monoQueue, Mono<R>, mono);
                newObject(CycleRight, monoQueue, Mono<R>, mono);
                newObject(MoveDown, monoQueue, Mono<R>, mono);
                newObject(MoveUp, monoQueue, Mono<R>, mono);
                newObject(MoveLeft, monoQueue, Mono<R>, mono);
                newObject(MoveRight, monoQueue, Mono<R>, mono);
                #ifndef SELECTED_ONLY
                newObject(MoveDownEnlarge, monoQueue, Mono<R>, mono);
                newObject(MoveRightEnlarge, monoQueue, Mono<R>, mono);
                #endif
                newObject(LineDown, monoQueue, Mono<R>, mono);
                newObject(LineRightDown, monoQueue, Mono<R>, mono);
                newObject(IsolatedHV, monoQueue, Mono<R>, mono);
                newObject(Isolated, monoQueue, Mono<R>, mono);
                newObject(BaloonsUp, monoQueue, Mono<R>, mono);
                newObject(FindSquare3x3, monoQueue, Mono<R>, mono);
                #ifndef SELECTED_ONLY
                newObject(FindEmptySquare3x3, monoQueue, Mono<R>, mono);
                newObject(FindDiamond3x3, monoQueue, Mono<R>, mono);
                #endif
                newObject(FindCross3x3, monoQueue, Mono<R>, mono);
                #ifndef SELECTED_ONLY
                newObject(FindSkew3x3, monoQueue, Mono<R>, mono);
                #endif
                newObject(CompleteSquare2x2, monoQueue, Mono<R>, mono);
                newObject(TrimBlack, monoQueue, Mono<R>, mono);
                newObject(JoinHorizontal, monoQueue, Mono<R>, mono);
                newObject(JoinVertical, monoQueue, Mono<R>, mono);
                newObject(LineHorizontal, monoQueue, Mono<R>, mono);
                newObject(LineVertical, monoQueue, Mono<R>, mono);
                newObject(FloodFillBorder, monoQueue, Mono<R>, mono);
            }
            forEach(Mono<R>, mono2, monoQueue) {
                if (mono_new || mono2_new) {
                    newObject(AndMono, monoQueue, Mono<R>, mono, mono2);
                    newObject(AndNotMono, monoQueue, Mono<R>, mono, mono2);
                    newObject(OrMono, monoQueue, Mono<R>, mono, mono2);
                    newObject(XorMono, monoQueue, Mono<R>, mono, mono2);
                    newObject(FloodFillWhite, monoQueue, Mono<R>, mono, mono2);
                    newObject(StampMono, monoQueue, Mono<R>, mono, mono2);
                    newObject(FractalMonoMono, monoQueue, Mono<R>, mono, mono2);
                    //newObject(JoinHorizontal2, monoQueue, Mono<R>, mono, mono2);
                    //newObject(JoinVertical2, monoQueue, Mono<R>, mono, mono2);
                }
            }
            forEach(Pos, pos, posQueue) {
                if (mono_new || pos_new) {
                    newObject(FloodFillPos, monoQueue, Mono<R>, mono, pos);
                }
            }
            forEach(Rect, rect, rectQueue) {
                if (mono_new || rect_new) {
                    newObject(CropMono, monoQueue, Mono<R>, mono, rect);
                }
            }
        }
        forEach(Pos, pos, posQueue) {
            #ifndef SELECTED_ONLY
            if (pos_new) {
                newObject(PosX, numQueue, Num, pos);
                newObject(PosY, numQueue, Num, pos);
            }
            #endif
            forEach(Pos, pos2, posQueue) {
                if (pos_new || pos2_new) {
                    newObject(RectPosPos, rectQueue, Rect, pos, pos2);
                }
            }
        }
        forEach(Rect, rect, rectQueue) {
            if (rect_new) {
                newObject(RectWidth, numQueue, Num, rect);
                newObject(RectHeight, numQueue, Num, rect);
                #ifndef SELECTED_ONLY
                newObject(RectX1, numQueue, Num, rect);
                newObject(RectY1, numQueue, Num, rect);
                newObject(RectX2, numQueue, Num, rect);
                newObject(RectY2, numQueue, Num, rect);
                newObject(RectX2M1, numQueue, Num, rect);
                newObject(RectY2M1, numQueue, Num, rect);
                #endif
                newObject(EnlargeRectByOne, rectQueue, Rect, rect);
                newObject(ShrinkRectByOne, rectQueue, Rect, rect);
                newObject(CornerTL, posQueue, Pos, rect);//TD
                newObject(CornerTR, posQueue, Pos, rect);
                newObject(RectCenter, posQueue, Pos, rect);
                newObject(CornerBL, posQueue, Pos, rect);
                newObject(CornerBR, posQueue, Pos, rect);
                newObject(BlackMono, monoQueue, Mono<R>, rect);
                newObject(WhiteMono, monoQueue, Mono<R>, rect);

                for (num_t a = 2; a <= 10; a++) {
                    for (num_t b = 0; b < a; b++) {
                        newObject(DivideW, rectQueue, Rect, rect, nums[a], nums[b]);
                        newObject(DivideH, rectQueue, Rect, rect, nums[a], nums[b]);
                    }
                } //TU
                newObject(CropImage, imageQueue, Image<R>, input, rect);
            }
            /*forEach(Col, col, colQueue) {//TD
                if (rect_new || col_new) {
                    newObject(ConstImage, imageQueue, Image<R>, rect, col);
                }
            }*/ //TU
        }
        forEach(Num, num1, numQueue) {
            forEach(Num, num2, numQueue) {
                if (num1_new || num2_new) {
                    newObject(PosXY, posQueue, Pos, num1, num2);
                    newObject(Minus, numQueue, Num, num1, num2);
                    #ifndef SELECTED_ONLY
                    newObject(Plus, numQueue, Num, num1, num2);
                    newObject(Divide, numQueue, Num, num1, num2);
                    newObject(Multiply, numQueue, Num, num1, num2);
                    newObject(Reminder, numQueue, Num, num1, num2);
                    newObject(Min, numQueue, Num, num1, num2);
                    newObject(Max, numQueue, Num, num1, num2);
                    #endif
                    newObject(Divisible, boolQueue, Bool, num1, num2);
                    #ifndef SELECTED_ONLY
                    newObject(Greater, boolQueue, Bool, num1, num2);
                    newObject(Smaller, boolQueue, Bool, num1, num2);
                    newObject(SmallerOrEquals, boolQueue, Bool, num1, num2);
                    newObject(GreaterOrEquals, boolQueue, Bool, num1, num2);
                    newObject(Equals, boolQueue, Bool, num1, num2);
                    newObject(NotEquals, boolQueue, Bool, num1, num2);
                    #endif
                }
            }
        }
        #ifndef SELECTED_ONLY
        forEach(Col, col1, colQueue) {
            forEach(Col, col2, colQueue) {
                if (col1_new || col2_new) {
                    newObject(EqualsCol, boolQueue, Bool, col1, col2);
                    newObject(NotEqualsCol, boolQueue, Bool, col1, col2);
                }
            }
        }
        #endif
        forEach(Bool, bool1, boolQueue) {
            #ifndef SELECTED_ONLY
            if (bool1_new) {
                newObject(Not, boolQueue, Bool, bool1);
            }
            forEach(Bool, bool2, boolQueue) {
                if (bool1_new || bool2_new) {
                    newObject(Or, boolQueue, Bool, bool1, bool2);
                    newObject(And, boolQueue, Bool, bool1, bool2);
                    newObject(Xor, boolQueue, Bool, bool1, bool2);
                    newObject(AndNot, boolQueue, Bool, bool1, bool2);
                }
            }
            forEach(Num, num1, numQueue) {
                forEach(Num, num2, numQueue) {
                    if (bool1_new || num1_new || num2_new) {
                        newObject(IfElseNum, numQueue, Num, bool1, num1, num2);
                    }
                }
            }
            forEach(Col, col1, colQueue) {
                forEach(Col, col2, colQueue) {
                    if (bool1_new || col1_new || col2_new) {
                        newObject(IfElseCol, colQueue, Col, bool1, col1, col2);
                    }
                }
            }
            #endif
            forEach(Mono<R>, mono1, monoQueue) {
                forEach(Mono<R>, mono2, monoQueue) {
                    if (bool1_new || mono1_new || mono2_new) {
                        newObject(IfElseMono, monoQueue, Mono<R>, bool1, mono1, mono2);
                    }
                }
            }
            #ifndef SELECTED_ONLY
            forEach(Image<R>, image1, imageQueue) {
                forEach(Image<R>, image2, imageQueue) {
                    if (image1_new || image1_new || image2_new) {
                        newObject(IfElseImage, imageQueue, Image<R>, bool1, image1, image2);
                    }
                }
            }
            #endif
        }
        forEach(RectList, rectList, rectListQueue) {
            if (rectList_new) {
                #ifndef SELECTED_ONLY
                newObject(RectListSize, numQueue, Num, rectList);
                newObject(PickLargestRect, rectQueue, Rect, rectList);
                newObject(PickLeftRect, rectQueue, Rect, rectList);
                newObject(PickRightRect, rectQueue, Rect, rectList);
                newObject(PickTopRect, rectQueue, Rect, rectList);
                newObject(PickBottomRect, rectQueue, Rect, rectList);
                #endif
                newObject(PickSmallestRect, rectQueue, Rect, rectList);
                #ifndef SELECTED_ONLY
                newObject(KeepSquaresRect, rectListQueue, RectList, rectList);
                newObject(KeepNotPointsRect, rectListQueue, RectList, rectList);
                newObject(KeepHorizontalLinesRect, rectListQueue, RectList, rectList);
                newObject(KeepVerticalLinesRect, rectListQueue, RectList, rectList);
                newObject(InflateRects, rectListQueue, RectList, rectList);
                #endif
                //not implemented newObject(FillRects, monoQueue, Mono<R>, rectList);
                //not implemented newObject(OutlineRects, monoQueue, Mono<R>, rectList);
                //not implemented newObject(MarkCornersOfRects, monoQueue, Mono<R>, rectList);
            }
        }

        #ifdef DEBUG
        printQueues();
        #endif
    }

    bool isSameSize() {
        for (int pair = 0; pair < inputSize; pair++) {
            Image<R> *in = inputImages[pair];
            Image<R> *out = outputImages[pair];
            num_t width = out->width;
            num_t height = out->height;
            if (width != in->width || height != in->height) {
                //cout << width << " " << (int)in->width << " " << height << " " << (int)in->height << endl;
                return false;
            }
        }
        return true;
    }

    virtual bool solveByRules() {
        if (!isSameSize()) {
            return false;
        }
        Image<R>* res = rulesModulo<PAIRS, R>(this, true);
        if (res != NULL) {
            foundSolution = res;
            res[0].print();
            cout << "RulesModulo (true)" << endl;
            return true;
        } else {
            res = rulesModulo<PAIRS, R>(this, false);
            if (res != NULL) {
                foundSolution = res;
                cout << "RulesModulo (false)" << endl;
                res[0].print();
                return true;
            }
        }
        return false;
    }

    virtual bool solveByAutomata() {
        if (!isSameSize()) {
            return false;
        }
        CellularAutomata<PAIRS, R> automata;
        Image<R>* res = automata.process(this);
        if (res != NULL) {
            foundSolution = res;
            cout << "CellularAutomata" << endl;
            res[0].print();
            return true;
        }
        return false;
    }

    virtual bool solve(int64_t maxTime = CLOCKS_PER_SEC * (int64_t)20,
        const std::string* rulesSolution = NULL,
        const std::string* automataSolution = NULL,
        const std::string* pastSolution = NULL) {
        try {
            const int64_t maxMaxTime = CLOCKS_PER_SEC * (int64_t)1200;
            if (maxTime > maxMaxTime) {
                maxTime = maxMaxTime;
            }
            end = clock() + maxTime;
            #ifdef DEBUG
                cout << "max time = " << double(maxTime) / CLOCKS_PER_SEC << " " << end << endl;
            #endif
            if (maxTime < 0 || end < 0) {
                cout << "ERROR: bad time" << endl;
                throw "bad time";
            }

            this->bestOutputString = getOutputString(rulesSolution, automataSolution, pastSolution);

            boolQueue = memory.allocate<Queue<TransformTempl<PAIRS, Bool> > >();
            numQueue = memory.allocate<Queue<TransformTempl<PAIRS, Num> > >();
            colQueue = memory.allocate<Queue<TransformTempl<PAIRS, Col> > >();
            posQueue = memory.allocate<Queue<TransformTempl<PAIRS, Pos> > >();
            rectQueue = memory.allocate<Queue<TransformTempl<PAIRS, Rect> > >();
            monoQueue = memory.allocate<Queue<TransformTempl<PAIRS, Mono<R> > > >();
            imageQueue = memory.allocate<Queue<TransformTempl<PAIRS, Image<R> > > >();
            monoListQueue = memory.allocate<Queue<TransformTempl<PAIRS, MonoList<R> > > >();
            rectListQueue = memory.allocate<Queue<TransformTempl<PAIRS, RectList > > >();

            set = memory.allocate<HashSet>();
            addConstants();
            for (int g = 0; ; g++) {
                cout << "Generation " << g << endl;
                MemState initialState = memory.save();
                generate();
                MemState endState = memory.save();
                if (initialState.cur == endState.cur) {
                    break;
                }
            }

            /*forEach(Image<R>, image, imageQueue) {
                cout << "start " << typeid(*image).name() << endl;
                for (int pair = 0; pair < PAIRS; pair++) {
                    image->print(pair);
                }
                cout << "hash " << image->hash() << endl;
            }
            forEach(Mono<R>, mono, monoQueue) {
                cout << "start " << typeid(*mono).name() << endl;
                for (int pair = 0; pair < PAIRS; pair++) {
                    mono->print(pair);
                }
                cout << "hash " << mono->hash() << endl;
            }*/

            return false;
        } catch(TransformTempl<PAIRS, Image<R> >*recipe) {
            foundSolution = memory.allocate<Image<R> >(testSize);
            for (int pair = 0; pair < testSize; pair++) {
                //cout << "test input " << pair << endl;
                input->setData(0, testInput[pair]);
                //input->print(0);
                recipe->recalcWithAncestors(0);
                //recipe->printRecipe();
                foundSolution[pair] = recipe->r[0];
            }

            if (PAIRS < min(inputSize, MAX_PAIRS)) {
                for (int pair = PAIRS; pair < inputSize; pair++) {
                    input->setData(0, inputImages[pair]);
                    recipe->recalcWithAncestors(0);
                    bool match = recipe->r[0] == *outputImages[pair];
                    cout << "pair " << pair << (match ? " matches" : " doesn't match") << endl;
                    if (!match) {
                        throw NeedFullPicture();
                    }
                }
            }
            recipe->printRecipe();
        }

        cout << "FOUND SOLUTION" << endl;
        for (int pair = 0; pair < testSize; pair++) {
            cout << "pair " << pair << endl;
            foundSolution[pair].print();
        }
        this->wasSolved = true;
        this->bestOutputString = getOutputString(rulesSolution, automataSolution, pastSolution);
        return true;
    }

    void testQueues() {
        end = clock() + CLOCKS_PER_SEC;
        boolQueue = memory.allocate<Queue<TransformTempl<PAIRS, Bool> > >();
        numQueue = memory.allocate<Queue<TransformTempl<PAIRS, Num> > >();
        colQueue = memory.allocate<Queue<TransformTempl<PAIRS, Col> > >();
        posQueue = memory.allocate<Queue<TransformTempl<PAIRS, Pos> > >();
        rectQueue = memory.allocate<Queue<TransformTempl<PAIRS, Rect> > >();
        monoQueue = memory.allocate<Queue<TransformTempl<PAIRS, Mono<R> > > >();
        imageQueue = memory.allocate<Queue<TransformTempl<PAIRS, Image<R> > > >();
        monoListQueue = memory.allocate<Queue<TransformTempl<PAIRS, MonoList<R> > > >();
        rectListQueue = memory.allocate<Queue<TransformTempl<PAIRS, RectList > > >();

        set = memory.allocate<HashSet>();

        int size = 0;
        forAll(Mono<R>, mono, monoQueue) {
            size++;
        }
        cout << "size " << size << endl;

        addConstants();
        size = 0;
        forAll(Num, num, numQueue) {
            size++;
        }
        cout << "size " << size << endl;


        for (int generation = 0; generation < 6; generation++) {
            cout << "Generation " << generation << " " << clock() - end << endl;
            numQueue->newGeneration();
            forEach(Num, num1, numQueue) {
                cout << (int)num1->r[0] << " " << num1_new << endl;
                if (generation != 3) {
                    forEach(Num, num2, numQueue) {
                        if (num1_new || num2_new) {
                            newObject(Plus, numQueue, Num, num1, num2);
                        }
                    }
                }
            }
        }
    }

    virtual bool confirmSolution() const {
        if (foundSolution != NULL && testOutput) {
            bool ok = true;
            //cout << "cs " << testSize << " " << foundSolution << " " << testOutput << endl;
            for (int pair = 0; pair < testSize; pair++) {
                //cout << pair << endl;
                //foundSolution[pair].print();
                //testOutput[pair]->print();
                if (!(foundSolution[pair] == *testOutput[pair])) {
                    ok = false;
                    break;
                }
            }
            return ok;
        }
        return false;
    }

    void printQueues() const {
        #ifdef DEBUG
            for (std::map<std::string, Counter>::const_iterator it = statistics.begin(); it != statistics.end(); ++it) {
                cout << it->first << "\t" << it->second.added << "\t" << it->second.all << endl;
            }
            cout << "bool " << boolQueue->size << endl;
            cout << "num " << numQueue->size << endl;
            cout << "col " << colQueue->size << endl;
            cout << "pos " << posQueue->size << endl;
            cout << "rect " << rectQueue->size << endl;
            cout << "mono " << monoQueue->size << endl;
            cout << "image " << imageQueue->size << endl;
            cout << "monoList " << monoListQueue->size << endl;
            cout << "rectList " << rectListQueue->size << endl;
            cout << "count " << set->getCount() << endl;
        #endif
        memory.print();
    }

    virtual void print() const {
        cout << "Task input_size=" << PAIRS << " test_size=" << testSize << " pixel_size=" << sizeof(R) << endl;
        for (int i = 0; i < PAIRS; i++) {
            cout << "Input " << i << endl;
            input->r[i].print();
            cout << endl;
            cout << "Output " << i << endl;
            output->r[i].print();
            cout << endl;
        }
        for (int i = 0; i < testSize; i++) {
            cout << "Test input " << i << endl;
            testInput[i]->print();
            cout << endl;
            if (testOutput) {
                cout << "Test output " << i << endl;
                testOutput[i]->print();
                cout << endl;
            }
        }
    }

    virtual void printTaskStats(int result) const {
        cout << "STAT," << id << ","
            << (result > 0 ? 1 : 0) << ","
            << (result > 1 ? 1 : 0) << ","
            << (result > 2 ? 1 : 0) << ","
            << inputSize << ","
            << testSize << ","
            << (int)inputImages[0]->width << "," //<=15
            << (int)inputImages[0]->height << ","//<=15
            << (int)colorTables.count[inputImages[0]->colors] << ","//<=6
            << (int)outputImages[0]->width << ","//<=13
            << (int)outputImages[0]->height << ","//<=16
            << (int)testInput[0]->width << ","
            << (int)testInput[0]->height << ","
            << ((int)inputImages[0]->width == (int)inputImages[0]->height ? 1 : 0) << ","
            << ((int)inputImages[0]->width == (int)outputImages[0]->width && (int)inputImages[0]->height == (int)outputImages[0]->height ? 1 : 0) << ","
            << ((int)inputImages[0]->width == (int)testInput[0]->width && (int)inputImages[0]->height == (int)testInput[0]->height ? 1 : 0) << endl;
    }


    virtual std::string getOutputImageString(const Image<R>& img) const {
        if (img.height > 0) {
            std::string res = "|";
            const R* bitmaps[COLORS];
            img.decomposeColors(bitmaps);
            for (int y = 0; y < img.height; y++) {
                for (int x = 0; x < img.width; x++) {
                    const R mask = ((R)1) << x;
                    for (int c = 0; c < COLORS; c++) {
                        const R* bitmap = bitmaps[c];
                        if (bitmap && (bitmap[y] & mask) != (R)0) {
                            res += (char)('0' + c);
                            break;
                        }
                    }
                }
                res += "|";
            }
            return res;
        } else {
            return "|0|";
        }
    }

    virtual std::string* getOutputStringArray() const {
        std::string * arr = new std::string[testSize];
        for (int i = 0; i < testSize; i++) {
            arr[i] = getOutputImageString(foundSolution[i]);
        }
        return arr;
    }

    virtual std::string getOutputString(
        const std::string* rulesSolution = NULL,
        const std::string* automataSolution = NULL,
        const std::string* pastSolution = NULL) const {
        std::string res;
        for (int i = 0; i < testSize; i++) {
            res += id + "_";
            res += (char)('0' + i);
            res += ",";
            int was = 0;
            if (foundSolution) {
                res += getOutputImageString(foundSolution[i]);
                was++;
            };
            if (pastSolution) {
                if (was) {
                    res += " ";
                }
                res += pastSolution[i];
                was++;
            };
            if (rulesSolution) {
                if (was) {
                    res += " ";
                }
                res += rulesSolution[i];
                was++;
            };
            if (automataSolution && was < 3) {
                if (was) {
                    res += " ";
                }
                res += automataSolution[i];
                was++;
            };
            if (!was) {
                res += "|0|";
            }
            res += "\n";
        }
        return res;
    }
};

JsonArray* readArray(std::string &json, int &pos) {
    JsonArray* node = new JsonArray();
    std::vector<JsonNode*> &arr = node->children;
    bool pushBack = true;
    while (pos < json.length()) {
        char c = json[pos];
        pos++;
        if (c == 'n') { //train, input
            pushBack = false;
        } else if (c == 'e' || c == 'o') { //test, output
            pushBack = true;
        } else if (c == '[' || c == '{') {
            if (pushBack) {
                arr.push_back(readArray(json, pos));
            } else {
                arr.insert(arr.begin(), readArray(json, pos));
            }
        } else if (c == ']' || c == '}') {
            break;
        } else if (c >= '0' && c <= '9') {
            JsonValue *pix = new JsonValue();
            pix->pixel = c - '0';
            arr.push_back(pix);
        }
    }
    return node;
}

std::string readFile(std::string path) {
    std::ifstream t(path);
    std::string json((std::istreambuf_iterator<char>(t)),
                     std::istreambuf_iterator<char>());
    if (json == "") {
        cout << "ERROR: File " << path << " not found" << endl;
        throw "file not found";
    }
    return json;
}

Task* readTask(std::string id, std::string jsonStr, int maxTrainSize, bool loadSolutions) {
    int pos = 0;
    JsonArray* json = readArray(jsonStr, pos);

    int maxSize = json->getMaxSize();
    int trainSize = json->getChildren()[0]->getChildren()[0]->getChildren().size();
    #ifdef DEBUG
        cout << "max size " << maxSize << endl;
        cout << "train size " << trainSize << endl;
    #endif
    if (trainSize > maxTrainSize) {
        trainSize = maxTrainSize;
    }

    Task *task = NULL;
    switch(trainSize) {
        case 0:
            cout << "ERROR no train examples for id " << id;
            throw "new train examples";
            break;
        case 1:
            if (maxSize <= 7) {
                task = new TaskParameterized<1, uint8_t>(id, json, loadSolutions);
            } else if (maxSize <= 15) {
                task = new TaskParameterized<1, uint16_t>(id, json, loadSolutions);
            } else if (maxSize <= 31) {
                task = new TaskParameterized<1, uint32_t>(id, json, loadSolutions);
            } else {
                task = new TaskParameterized<1, uint64_t>(id, json, loadSolutions);
            }
            break;
        case 2:
            if (maxSize <= 7) {
                task = new TaskParameterized<2, uint8_t>(id, json, loadSolutions);
            } else if (maxSize <= 15) {
                task = new TaskParameterized<2, uint16_t>(id, json, loadSolutions);
            } else if (maxSize <= 31) {
                task = new TaskParameterized<2, uint32_t>(id, json, loadSolutions);
            } else {
                task = new TaskParameterized<2, uint64_t>(id, json, loadSolutions);
            }
            break;
        case 3:
            if (maxSize <= 7) {
                task = new TaskParameterized<3, uint8_t>(id, json, loadSolutions);
            } else if (maxSize <= 15) {
                task = new TaskParameterized<3, uint16_t>(id, json, loadSolutions);
            } else if (maxSize <= 31) {
                task = new TaskParameterized<3, uint32_t>(id, json, loadSolutions);
            } else {
                task = new TaskParameterized<3, uint64_t>(id, json, loadSolutions);
            }
            break;
        case 4:
            if (maxSize <= 7) {
                task = new TaskParameterized<4, uint8_t>(id, json, loadSolutions);
            } else if (maxSize <= 15) {
                task = new TaskParameterized<4, uint16_t>(id, json, loadSolutions);
            } else if (maxSize <= 31) {
                task = new TaskParameterized<4, uint32_t>(id, json, loadSolutions);
            } else {
                task = new TaskParameterized<4, uint64_t>(id, json, loadSolutions);
            }
            break;
        case 5:
            if (maxSize <= 7) {
                task = new TaskParameterized<5, uint8_t>(id, json, loadSolutions);
            } else if (maxSize <= 15) {
                task = new TaskParameterized<5, uint16_t>(id, json, loadSolutions);
            } else if (maxSize <= 31) {
                task = new TaskParameterized<5, uint32_t>(id, json, loadSolutions);
            } else {
                task = new TaskParameterized<5, uint64_t>(id, json, loadSolutions);
            }
            break;
        case 6:
            if (maxSize <= 7) {
                task = new TaskParameterized<6, uint8_t>(id, json, loadSolutions);
            } else if (maxSize <= 15) {
                task = new TaskParameterized<6, uint16_t>(id, json, loadSolutions);
            } else if (maxSize <= 31) {
                task = new TaskParameterized<6, uint32_t>(id, json, loadSolutions);
            } else {
                task = new TaskParameterized<6, uint64_t>(id, json, loadSolutions);
            }
            break;
        case 7:
            if (maxSize <= 7) {
                task = new TaskParameterized<7, uint8_t>(id, json, loadSolutions);
            } else if (maxSize <= 15) {
                task = new TaskParameterized<7, uint16_t>(id, json, loadSolutions);
            } else if (maxSize <= 31) {
                task = new TaskParameterized<7, uint32_t>(id, json, loadSolutions);
            } else {
                task = new TaskParameterized<7, uint64_t>(id, json, loadSolutions);
            }
            break;
        case 8:
            if (maxSize <= 7) {
                task = new TaskParameterized<8, uint8_t>(id, json, loadSolutions);
            } else if (maxSize <= 15) {
                task = new TaskParameterized<8, uint16_t>(id, json, loadSolutions);
            } else if (maxSize <= 31) {
                task = new TaskParameterized<8, uint32_t>(id, json, loadSolutions);
            } else {
                task = new TaskParameterized<8, uint64_t>(id, json, loadSolutions);
            }
            break;
        case 9:
            if (maxSize <= 7) {
                task = new TaskParameterized<9, uint8_t>(id, json, loadSolutions);
            } else if (maxSize <= 15) {
                task = new TaskParameterized<9, uint16_t>(id, json, loadSolutions);
            } else if (maxSize <= 31) {
                task = new TaskParameterized<9, uint32_t>(id, json, loadSolutions);
            } else {
                task = new TaskParameterized<9, uint64_t>(id, json, loadSolutions);
            }
            break;
        default:
            if (maxSize <= 7) {
                task = new TaskParameterized<10, uint8_t>(id, json, loadSolutions);
            } else if (maxSize <= 15) {
                task = new TaskParameterized<10, uint16_t>(id, json, loadSolutions);
            } else if (maxSize <= 31) {
                task = new TaskParameterized<10, uint32_t>(id, json, loadSolutions);
            } else {
                task = new TaskParameterized<10, uint64_t>(id, json, loadSolutions);
            }
            break;
    }
    delete json;
    return task;
}

#ifdef RECIPE_STATS
    void printRecipeStats() {
        for (std::map<std::string, Counter>::const_iterator it = recipeStats.begin(); it != recipeStats.end(); ++it) {
            cout << it->first << "\t" << it->second.added << endl;
        }
    }
#endif

bool rejectedConfirmed;
bool rulesConfirmed;
bool automataConfirmed;
Task* solve(std::string id, std::string jsonStr, int64_t maxTime, bool knownData) {
    cout << id << endl;
    rejectedConfirmed = false;
    rulesConfirmed = false;
    automataConfirmed = false;
    Task * task = readTask(id, jsonStr, MIN_PAIRS, true);
    #ifdef SKIP_IDLE_PASS
    if (!knownData) {
    #endif
        const std::string* rulesSolution = NULL;
        const std::string* automataSolution = NULL;
        const std::string* pastSolution = NULL;
        try {
            try {
                if (task->solveByRules()) {
                    rulesSolution = task->getOutputStringArray();
                    task->wasSolved = true;
                    if (task->confirmSolution()) {
                        cout << "The rules solution was ok" << endl;
                        rulesConfirmed = true;
                    }
                    task->clearSolution();
                }
                #ifdef USE_AUTOMATA
                if (task->solveByAutomata()) {
                    automataSolution = task->getOutputStringArray();
                    task->wasSolved = true;
                    if (task->confirmSolution()) {
                        cout << "The cellular automata solution was ok" << endl;
                        automataConfirmed = true;
                    }
                    task->clearSolution();
                }
                #endif
                task->bestOutputString = task->getOutputString(rulesSolution, automataSolution, pastSolution);

                #ifdef SMALL_ONLY
                    bool smallEnough = task->isSmall();
                    if (smallEnough) {
                        task->solve(maxTime, rulesSolution, automataSolution);
                    }
                #else
                        task->solve(maxTime, rulesSolution, automataSolution);
                #endif
            } catch(NeedFullPicture ex) {
                cout << "Some outputs doesn't match, trying again for all inputs" << endl;
                if (task->confirmSolution()) {
                    cout << "The rejected solution was ok" << endl;
                    rejectedConfirmed = true;
                }
                pastSolution = task->getOutputStringArray();
                delete task;
                memory.print();
                memory.clear();

                task = readTask(id, jsonStr, MAX_PAIRS, true);
                task->solve(maxTime * 3L, rulesSolution, automataSolution, pastSolution);
            }
        } catch(char const *ex) {
            cerr << ex << endl;
        }
        if (rulesSolution != NULL) {
            delete[] rulesSolution;
        }
        if (automataSolution != NULL) {
            delete[] automataSolution;
        }
        if (pastSolution != NULL) {
            delete[] pastSolution;
        }
    #ifdef SKIP_IDLE_PASS
    }
    #endif
    return task;
}

std::string solveDir(std::string path, int64_t maxTime) {
    int64_t end = clock() + maxTime * CLOCKS_PER_SEC;

    std::vector<std::string> files;
    struct dirent *ent;
    DIR *dir = opendir(path.c_str());
    std::string ending = ".json";
    bool knownData = false;
    while ((ent = readdir (dir)) != NULL) {
        std::string name = ent->d_name;
        if (name == "00576224.json") {
            knownData = true;
        }
        if (name.size() < 6 || !std::equal(ending.rbegin(), ending.rend(), name.rbegin())) {
            continue;
        }
        files.push_back(name);
    }
    closedir(dir);

    std::sort(files.begin(), files.end());

    std::string output = "output_id,output\n";
    int solved = 0;
    int confirmed = 0;
    int cntFiles = files.size();
    for(int i = 0; i < files.size(); i++) {
        std::string name = files[i];
        std::string id = name;
        id.resize(id.size() - 5);
        std::string jsonStr = readFile(path + '/' + name);

        int64_t cl = clock();
        if (cl > end) {
            cout << "End of time for all tasks" << endl;
            break;
        }
        Task * task = solve(id, jsonStr, (end - cl) / ((int64_t) cntFiles + 3), knownData);
        int level = 0;
        if (task->wasSolved) {
            solved++;
            level = 1;
            if (rejectedConfirmed) {
                level = 2;
                cout << "REJECTED SOLUTION CONFIRMED" << endl;
            }
            if (rulesConfirmed) {
                level = 3;
                cout << "RULES SOLUTION CONFIRMED" << endl;
            }
            if (automataConfirmed) {
                level = 3;
                cout << "AUTOMATA SOLUTION CONFIRMED" << endl;
            }
            if (task->confirmSolution()) {
                level = 3;
                cout << "CONFIRMED" << endl;
            }
        }
        if (level == 3) {
            confirmed++;
            cout << "number of confirmed " << confirmed << endl;
        }
        task->printTaskStats(level);

        cout << task->bestOutputString << endl;
        output += task->bestOutputString;
        delete task;
        memory.print();
        memory.clear();
        cntFiles--;
    }
    cout << output;
    cout << "Solved " << solved << " tasks, confirmed " << confirmed << endl;

    #ifdef SKIP_IDLE_PASS
    if (knownData) {
        cout << "(Skipped idle pass)" << endl;
    }
    #endif

    ofstream subm;
    subm.open("submission.csv");
    subm << output;
    subm.close();

    return output;
}

void testTask(std::string branch, std::string id) {
    std::string path = "../ARC/data/" + branch + "/" + id + ".json";
    std::string jsonStr = readFile(path);

    try {
        Task* task = solve(id, jsonStr, CLOCKS_PER_SEC * 2L, false);
        cout << task->bestOutputString;
        if (task->wasSolved && task->confirmSolution()) {
            cout << "CONFIRMED" << endl;
        }
        delete task;
        //memory.clear();
    } catch (char const *ex) {
        cerr << ex << endl;
    }
}

void testOperations() {
    testAll<2, uint8_t>(0, 0);
    testAll<2, uint8_t>(1, 1);
    testAll<2, uint8_t>(2, 2);
    testAll<2, uint8_t>(5, 11);
    testAll<3, uint8_t>(6, 10);
    testAll<3, uint8_t>(8, 8);
    testAll<3, uint16_t>(10, 11);
    testAll<3, uint16_t>(11, 10);
    testAll<3, uint16_t>(16, 16);
    testAll<3, uint32_t>(25, 11);
    testAll<3, uint32_t>(11, 25);
    testAll<3, uint32_t>(32, 3);

    testAll<3, uint32_t>(30, 30);
    testAll<3, uint64_t>(40, 11);
    testAll<3, uint64_t>(11, 40);
    testAll<3, uint64_t>(64, 3);
    testAll<3, uint64_t>(3, 64);
    testAll<7, uint64_t>(64, 64);
}

void testHash() {
    HashSet set(20);
    std::string dataA[] = {
        "2221002020222",
        "0201111111111",
        "2222222222111",
        "1100010212112",
        "0001001010100",
        "0000021102222",
        "0010100200200",
        "0001021222222",
        "0010100200222",
        "0000000000001"
    };
    TransformTempl<1, Image<uint16_t> > * img = (TransformTempl<1, Image<uint16_t> >*) text2source(10, dataA);
    cout << "img " << set.addIfAbsent<TransformTempl<1, Image<uint16_t> > >(img) << " " << true << endl;
    cout << "img " << set.addIfAbsent<TransformTempl<1, Image<uint16_t> > >(img) << " " << false << endl;

    NotBackground<1, uint16_t> *mono = memory.allocate<NotBackground<1, uint16_t> >();
    mono->setData(img);
    mono->recalc(0);
    cout << "mono " << set.addIfAbsent<TransformTempl<1, Mono<uint16_t> > >(mono) << " " << true << endl;
    cout << "mono " << set.addIfAbsent<TransformTempl<1, Mono<uint16_t> > >(mono) << " " << false << endl;

    CycleDown<1, uint16_t> *down1 = memory.allocate<CycleDown<1, uint16_t> >();
    down1->setData(mono);
    down1->recalc(0);
    CycleUp<1, uint16_t> *up1 = memory.allocate<CycleUp<1, uint16_t> >();
    up1->setData(down1);
    up1->recalc(0);

    CycleUp<1, uint16_t> *up2 = memory.allocate<CycleUp<1, uint16_t> >();
    up2->setData(mono);
    up2->recalc(0);
    CycleDown<1, uint16_t> *down2 = memory.allocate<CycleDown<1, uint16_t> >();
    down2->setData(up2);
    down2->recalc(0);

    cout << "down1 " << set.addIfAbsent<TransformTempl<1, Mono<uint16_t> > >(down1) << " " << true << endl;
    cout << "up1 " << set.addIfAbsent<TransformTempl<1, Mono<uint16_t> > >(up1) << " " << false << endl;
    cout << "down1 " << set.addIfAbsent<TransformTempl<1, Mono<uint16_t> > >(down1) << " " << false << endl;
    cout << "up1 " << set.addIfAbsent<TransformTempl<1, Mono<uint16_t> > >(up1) << " " << false << endl;
    cout << "up2 " << set.addIfAbsent<TransformTempl<1, Mono<uint16_t> > >(up2) << " " << true << endl;
    cout << "down2 " << set.addIfAbsent<TransformTempl<1, Mono<uint16_t> > >(down2) << " " << false << endl;
    cout << "up2 " << set.addIfAbsent<TransformTempl<1, Mono<uint16_t> > >(up2) << " " << false << endl;
    cout << "down2 " << set.addIfAbsent<TransformTempl<1, Mono<uint16_t> > >(down2) << " " << false << endl;
    cout << "count " << set.getCount() << endl;
}

void testSolving() {
    std::string json = "{\"test\": [{\"input\": [[1, 1], [1, 0]]}], \"train\": [{\"input\": [[0, 1, 0, 1, 1], [2, 2, 0, 1, 2]], \"output\": [[0, 0, 0, 0, 0], [0, 1, 0, 1, 1]]}]}";
    Task *task = readTask("test", json, 7, false);
    task->solve();
    cout << task->bestOutputString;
    delete task;
}

void testQueues() {
    std::string json = "{\"test\": [{\"input\": [[1, 1], [1, 0]]}], \"train\": [{\"input\": [[0, 1, 0, 1, 1], [2, 2, 0, 1, 2]], \"output\": [[0, 0, 0, 0, 0], [0, 1, 0, 1, 1]]}]}";
    TaskParameterized<1, uint8_t> *task = (TaskParameterized<1, uint8_t> *)readTask("test", json, 7, false);
    task->testQueues();
}

void handler(int sig) {
    void *array[10];
    size_t size;

    // get void*'s for all entries on the stack
    size = backtrace(array, 10);

    // print out all the frames to stderr
    fprintf(stderr, "Error: signal %d:\n", sig);
    backtrace_symbols_fd(array, size, STDERR_FILENO);
    exit(1);
}

int main() {
    signal(SIGSEGV, handler);
    try {
        int64_t begin = clock();

        //testTask("training", "253bf280"); //joins - works
        //testTask("training", "0520fde7"); //divideW, Xor - works
        //testTask("training", "06df4c85");
        //testTask("training", "1cf80156"); //works
        //test2();
        //test3();
        //test4();
        //testTask("training", "00d62c1b"); //flood - works for 7
        //testTask("training", "1f85a75f");
        //testTask("evaluation", "c1990cce");

        //carpet patching:
        /*testTask("training", "05269061");
        testTask("training", "0dfd9992");//ok
        testTask("training", "29ec7d0e");//ok
        testTask("training", "3631a71a");
        testTask("training", "484b58aa");//ok
        testTask("training", "c3f564a4");//ok
        testTask("training", "dc0a314f"); // more complicated
        testTask("training", "e26a3af2");
        testTask("training", "ff805c23");
        testTask("evaluation", "0934a4d8");
        testTask("evaluation", "903d1b4a");
        testTask("evaluation", "929ab4e9");
        testTask("evaluation", "c663677b");//ok
        testTask("evaluation", "ca8f78db");//ok
        testTask("evaluation", "de493100");
        testTask("evaluation", "e66aafb8");//ok
        testTask("evaluation", "e95e3d8e");
        testTask("evaluation", "ea959feb");
        testTask("evaluation", "f4081712");
        testTask("evaluation", "f9d67f8b");  // with translation
        testTask("training", "73251a56"); // carpet with extrapolation
        testTask("training", "9ecd008a"); // carpet with symmetry
        testTask("training", "b8825c91"); // carpet with symmetry
        testTask("evaluation", "1e97544e"); // carpet with extrapolation
        testTask("evaluation", "25094a63");
        testTask("evaluation", "47996f11"); // with translation
        testTask("evaluation", "4aab4007");
        testTask("evaluation", "67b4a34d");
        testTask("evaluation", "981571dc"); //with translation
        testTask("evaluation", "af22c60d"); //with translation
        */

        //examples from https://www.kaggle.com/zaharch/arc-c-approach
        /*testTask("training", "3bdb4ada"); //LATER: grid in grid
        testTask("training", "63613498"); //HARD: color sharing between shapes
        testTask("training", "a5f85a15"); //modulo2 column
        testTask("training", "bda2d7a6"); //LATER: separate coloring harder case
        testTask("evaluation", "0692e18c"); //works - zoom-in with reversed colors
        testTask("evaluation", "1da012fc"); //HARD: color sharing between shapes
        testTask("evaluation", "45737921"); //property of adjacent color
        testTask("evaluation", "62ab2642"); //smallest and biggest shape property
        testTask("training", "1caeab9d"); //LATER: shapes moving
        testTask("training", "ba97ae07"); //LATER: need 3 props?
        testTask("training", "d037b0a7"); //neighbor up one prop
        testTask("evaluation", "f823c43c"); //denoising
        testTask("training", "aedd82e4"); //works - single point shape
        testTask("evaluation", "0a2355a6"); //count holes inside
        testTask("training", "694f12f3"); //shape size, ordered per grid
        testTask("training", "b230c067"); //frequency of appearance of a shape
        testTask("training", "9565186b"); //works - LATER: lvl1 is not enough, need to go into lvl2
        testTask("training", "150deff5"); //HARD: fit two shapes into a complex shape
        testTask("training", "1e0a9b12"); //LATER: cells moving down
        testTask("training", "22eb0ac0"); //color to the left/right
        testTask("training", "25ff71a9"); //works - LATER: shapes moving one down
        */
        //testTask("training", "28e73c20"); //spiral
        //testTask("evaluation", "69889d6e"); //for cellular automata

        //testTask("evaluation", "f5c89df1");
        //testTask("training", "25ff71a9");
        //testTask("evaluation", "22a4bbc2");
        //testTask("training", "ff28f65a");
        //testTask("training", "9f236235");
        //testTask("evaluation", "a8610ef7"); //color 8???
        //testTask("training", "a5f85a15"); //unsuccessful combo
        //testTask("training", "3af2c5a8"); //unsuccessful combo
        //testOperations();
        //testHash();
        //testSolving();
        //testQueues();
        //testTask("evaluation", "22a4bbc2"); // no generation
        //testTask("evaluation", "25094a63"); // no generation
        //testTask("evaluation", "2546ccf6"); // no generation
        //testTask("evaluation", "73ccf9c2"); //pair 2 matches but the result not
        //testTask("training", "1f85a75f"); //not cleaning lists
        //testTask("training", "ba26e723"); //infinite loop?
        //testTask("training", "017c7c7b");
        //testTask("evaluation", "5783df64"); //npe in ColorChannelCombiner::setChannel
        //testTask("training", "36fdfd69"); //error
        //testTask("training", "0dfd9992"); //error in carpet
        //testTask("training", "d8c310e9"); //should be easy carpet patching??
        //testTask("training", "0d3d703e"); //error
        //testTask("training", "2204b7a8");
        /*testTask("training", "321b1fc6");
        testTask("training", "3345333e");
        testTask("training", "3bdb4ada");
        testTask("training", "4347f46a");
        testTask("training", "60b61512");*/
        /*testTask("training", "63613498");
        testTask("training", "7e0986d6");
        testTask("training", "a5f85a15");
        testTask("training", "aabf363d");
        testTask("training", "b230c067");*/
        /*testTask("training", "0d3d703e"); //ok
        testTask("training", "b1948b0a"); //ok
        testTask("training", "ba26e723"); //bad sol
        testTask("training", "c8f0f002"); //ok
        testTask("training", "d406998b"); //ok
        testTask("evaluation", "332efdb3");*/ //ok

        solveDir("../ARC/data/training", 600);
        solveDir("../ARC/data/evaluation", 600);
        //solveDir("/kaggle/input/abstraction-and-reasoning-challenge/test", 3600 * 9 - 1200 - 27*60);

        #ifdef RECIPE_STATS
            printRecipeStats();
            recipeStats.clear();
        #endif

        int64_t end = clock();
        double elapsed = double(end - begin) / CLOCKS_PER_SEC;
        memory.print();
        cout << "Time " << elapsed << endl;
        #ifdef DEBUG
            cout << "Objects per second " << memory.getObjectsNum() / elapsed << endl;
        #endif
        return 0;
    } catch(char const* ex) {
        cout << ex << endl;
    }
}
//TODO
//try to send figures when no other idea


