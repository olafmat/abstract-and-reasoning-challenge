//%%writefile main.cpp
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

#define COLORS 10
#define MAX_SIZE 64 /*30*/
#define MAX_LIST_LENGTH 4096
//#define SKIP_IDLE_PASS
//#define DEBUG
//#define RECIPE_STATS
#define DEB cout << __LINE__ << endl

typedef int8_t col_t;
typedef int8_t num_t;
#pragma pack(1)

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

    virtual bool foundIdentical(Item *obj)=0;
};

class Hasheable: public Item {
public:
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
        long hash = item->hash();
        int ptr = ((hash << 2) ^ (hash >> (this->bits - 2))) & mask;
        bool rolled = false;
        bool important = false;
        while (true) {
            if (!table[ptr]) {
                table[ptr] = item;
                count++;
                if (count > limit) {
                    memory.print();
                    throw "hashset overflow 1";
                }
                return item;
            }
            if (table[ptr]->matches(item)) {
                if (table[ptr]->foundIdentical(item)) {
                    important = true;
                } else if (!important) {
                    return (T2*)table[ptr];
                }
            }
            ptr++;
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
        long hash = item->hash();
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
                //cout << typeid(*table[ptr]).name() << endl;
                item->foundIdentical(table[ptr]);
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

    static Rect empty() {
        static Rect rect;
        rect.x1 = 0;
        rect.y1 = 0;
        rect.x2 = 0;
        rect.y2 = 0;
        return rect;
    }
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

    static Mono<R> empty() {
        static Mono<R> mono;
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
        return 74925956328L + (this->height << 16) + (this->width << 8) + this->hashR(bitmap) + 56385 * color;
    }

    bool operator == (const Mono<R> &obj) const {
        if (obj.width != this->width || obj.height != this->height || obj.color != this->color) {
            return false;
        }
        const R* bitmap1 = this->bitmap ? this->bitmap : zeroMask<R>();
        const R* bitmap2 = obj.bitmap ? obj.bitmap : zeroMask<R>();
        return !memcmp(bitmap1, bitmap2, this->height * sizeof(R));
    }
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

    void decomposeColors(const R** bitmaps) const {
        memset(bitmaps, 0, sizeof(R*) * COLORS);
        forColors(this) {
            bitmaps[currentColor] = bitmap;
        }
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
        for(int col = 0; col < COLORS; col++) {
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
            return !memcmp(this->bitmaps, img.bitmaps, colorTables.count[this->colors] * this->height * sizeof(R));
        }
        forColors2(this, &img) {
            if (memcmp(isBitmap1 ? bitmap1 : zeroMask<R>(), isBitmap2 ? bitmap2 : zeroMask<R>(), this->height * sizeof(R))) {
                return false;
            }
        }
        return true;
    }

    static Image<R> empty() {
        static Image<R> img;
        img.bitmaps = memory.allocate<R>(0);
        img.width = 0;
        img.height = 0;
        img.colors = 0;
        return img;
    }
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
};

template<typename R> struct MonoList: public List<MonoRect<R> > {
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


template<int WORLDS, typename R> struct TestData;

class Transform: public Hasheable {
public:
    virtual bool isReasonable() const {
        return true;
    }

    virtual void recalc(const int world)=0;

    virtual void recalcWithAncestors(int world, std::set<Transform*> &calculated)=0;

    void recalcWithAncestors(int world) {
        std::set<Transform*> *calculated = new std::set<Transform*>();
        recalcWithAncestors(world, *calculated);
        delete calculated;
    }

    virtual void print(int world) const=0;

    virtual void printRecipe(std::string indent = "")=0;

    virtual bool foundIdentical(Item *obj) {
        return false;
    }

    virtual bool isGoal() {
        return false;
    }

    virtual ~Transform() {};
};

template <int WORLDS, class V1, class V2> bool isSameSize(const V1* imgs, const V2* target) {
    for (int world = 0; world < WORLDS; world++) {
        const V1 *c1 = imgs + world;
        const V2 *c2 = target + world;
        if (c1 -> width != c2 -> width || c1 -> height != c2 -> height) {
            return false;
        }
    }
    return true;
}

template <int WORLDS, class V> class TransformTempl: public Transform {
public:
    TransformTempl<WORLDS, V>* next;
    V r[WORLDS];

    virtual bool couldBeSolution(const TransformTempl<WORLDS, V>* target) const {
        return false;
    }

    virtual void setAllData(const V* r) {
        cout << "ERROR: setAllData called not for Source" << endl;
        throw "ERROR: setAllData called not for Source";
    }

    void recalcAll() {
        for (int w = 0; w < WORLDS; w++) {
            this->recalc(w);
        }
    }

    bool verify() {
        for (int world = 0; world < WORLDS; world++) {
            if (!this->r[world].verify()) {
                return false;
            }
        };
        return true;
    }

    virtual long hash() const {
        long h = 0;
        for (int w = 0; w < WORLDS; w++) {
            h += (h * 7321) ^ r[w].hash();
        }
        return h;
    }

    virtual void print(int world) const {
        r[world].print();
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
        const TransformTempl<WORLDS, V>* obj2 = dynamic_cast<const TransformTempl<WORLDS, V>*>(obj);
        if (!obj2) {
            return false;
        }
        for (int w = 0; w < WORLDS; w++) {
            if (!(r[w] == obj2->r[w])) {
                return false;
            }
        }
        return true;
    }

    virtual ~TransformTempl() {};
};

template<int WORLDS, class V> class Source: public TransformTempl<WORLDS, V> {
public:
    Source() {
    }

    void setData(int world, const V* r) {
        this->r[world] = *r;
    }

    virtual void setAllData(const V* r) {
        for (int world = 0; world < WORLDS; world++) {
            setData(world, r);
        }
    }

    virtual void recalc(const int world) {
    }

    virtual void recalcWithAncestors(int world, std::set<Transform*> &calculated) {
        calculated.insert(this);
    }

    virtual void printRecipe(std::string indent = "") {
        TransformTempl<WORLDS, V>::printRecipe(indent);
        for (int world = 0; world < WORLDS; world++) {
            cout << indent << "    ";
            this->r[world].print(true);
        }
    }

    virtual ~Source() {};
};

template<int WORLDS, class V, class S1> class Transform1: public TransformTempl<WORLDS, V> {
public:
    TransformTempl<WORLDS, S1> *s1;

    void setData(TransformTempl<WORLDS, S1>* source) {
        this->s1 = source;
    }

    virtual void recalcWithAncestors(int world, std::set<Transform*> &calculated) {
        if (!calculated.count(this)) {
            calculated.insert(this);
            s1->recalcWithAncestors(world, calculated);
            this->recalc(world);
        }
    }

    virtual void printRecipe(std::string indent = "") {
        TransformTempl<WORLDS, V>::printRecipe(indent);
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

template<int WORLDS, class V, class S1, class S2> class Transform2: public TransformTempl<WORLDS, V> {
public:
    TransformTempl<WORLDS, S1> *s1;
    TransformTempl<WORLDS, S2> *s2;

    void setData(TransformTempl<WORLDS, S1>* s1, TransformTempl<WORLDS, S2>* s2) {
        this->s1 = s1;
        this->s2 = s2;
    }

    virtual void recalcWithAncestors(int world, std::set<Transform*> &calculated) {
        if (!calculated.count(this)) {
            calculated.insert(this);
            s1->recalcWithAncestors(world, calculated);
            s2->recalcWithAncestors(world, calculated);
            this->recalc(world);
        }
    }

    virtual void printRecipe(std::string indent = "") {
        TransformTempl<WORLDS, V>::printRecipe(indent);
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

template<int WORLDS, class V, class S1, class S2, class S3> class Transform3: public TransformTempl<WORLDS, V> {
public:
    TransformTempl<WORLDS, S1> *s1;
    TransformTempl<WORLDS, S2> *s2;
    TransformTempl<WORLDS, S3> *s3;

    void setData(TransformTempl<WORLDS, S1>* s1, TransformTempl<WORLDS, S2>* s2, TransformTempl<WORLDS, S3>* s3) {
        this->s1 = s1;
        this->s2 = s2;
        this->s3 = s3;
    }

    virtual void recalcWithAncestors(int world, std::set<Transform*> &calculated) {
        if (!calculated.count(this)) {
            calculated.insert(this);
            s1->recalcWithAncestors(world, calculated);
            s2->recalcWithAncestors(world, calculated);
            s3->recalcWithAncestors(world, calculated);
            this->recalc(world);
        }
    }

    virtual void printRecipe(std::string indent = "") {
        TransformTempl<WORLDS, V>::printRecipe(indent);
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

template<int WORLDS, typename R> class OverlayImage: public Transform2<WORLDS, Image<R>, Image<R>, Image<R> > {
public:
    virtual bool couldBeSolution(const TransformTempl<WORLDS, Image<R> >* target) const {
        return isSameSize<WORLDS, Image<R>, Image<R> >(this->s1->r, target->r);
    }

    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<WORLDS, Image<R>, Image<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int world) {
        const Image<R> &c1 = this->s1->r[world];
        const Image<R> &c2 = this->s2->r[world];
        const num_t width = c1.width;
        const num_t width2 = c2.width;
        const num_t height = c1.height;
        const num_t minHeight = min(height, c2.height);
        Image<R> &res = this->r[world];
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

    static OverlayImage<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        OverlayImage<WORLDS, R> *obj = memory.allocate<OverlayImage<WORLDS, R> >();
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
                //cout << "col2 " << (int)cur << " " << bitmap << " " << bitmap2 << endl;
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

template<int WORLDS, typename R> class OverlayMono: public Transform3<WORLDS, Image<R>, Image<R>, Mono<R>, Col> {
public:
    virtual bool couldBeSolution(const TransformTempl<WORLDS, Image<R> >* target) const {
        return isSameSize<WORLDS, Image<R>, Image<R> >(this->s1->r, target->r); //TODO colors
    }

    virtual bool isReasonable() const {
        const Col* c3 = this->s3->r;
        for (int world = 0; world < WORLDS; world++) {
            if ((col_t)c3[world] < 0) {
                return false;
            }
        }
        return isSameSize<WORLDS, Image<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int world) {
        const Image<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
        const col_t col = ensureCol(this->s3->r[world]);
        Image<R> &res = this->r[world];
        overlayMono<R>(res, c1, c2, col);
    }

    static OverlayMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        OverlayMono<WORLDS, R> *obj = memory.allocate<OverlayMono<WORLDS, R> >();
        obj->setData(data.img1, data.mono1, data.c1);
        return obj;
    }

    virtual ~OverlayMono() {};
};

template<int WORLDS, typename R> class OverlayOriginalColor: public Transform2<WORLDS, Image<R>, Image<R>, Mono<R> > {
public:
    virtual bool couldBeSolution(const TransformTempl<WORLDS, Image<R> >* target) const {
        return isSameSize<WORLDS, Image<R>, Image<R> >(this->s1->r, target->r); //TODO colors
    }

    virtual bool isReasonable() const {
        const Mono<R>* c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            if (c2[world].color < 0) {
                return false;
            }
        }
        return isSameSize<WORLDS, Image<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int world) {
        const Image<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
        const col_t col =  ensureCol(c2.color);
        /*cout << "WORLD " << world << endl;
        c1.print();
        c2.print();
        cout << "color " << (int)col << endl;*/
        Image<R> &res = this->r[world];
        overlayMono<R>(res, c1, c2, col);
    }

    static OverlayOriginalColor<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        OverlayOriginalColor<WORLDS, R> *obj = memory.allocate<OverlayOriginalColor<WORLDS, R> >();
        obj->setData(data.img1, data.mono1);
        return obj;
    }

    virtual ~OverlayOriginalColor() {};
};

template<int WORLDS, typename R> class ImageDifference: public Transform2<WORLDS, Image<R>, Image<R>, Image<R> > {
public:
    bool reversible;

    virtual bool couldBeSolution(const TransformTempl<WORLDS, Image<R> >* target) const {
        return isSameSize<WORLDS, Image<R>, Image<R> >(this->s1->r, target->r);
    }

    virtual bool isReasonable() const {
        return isSameSize<WORLDS, Image<R>, Image<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int world) {
        const Image<R> &c1 = this->s1->r[world];
        const Image<R> &c2 = this->s2->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        Image<R> &res = this->r[world];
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

    static ImageDifference<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        ImageDifference<WORLDS, R> *obj = memory.allocate<ImageDifference<WORLDS, R> >();
        obj->setData(data.img1, data.img2);
        return obj;
    }

    virtual ~ImageDifference() {};
};

template<int WORLDS, typename R> class FindImage: public Transform2<WORLDS, RectList, Image<R>, Image<R> > {
public:
    virtual bool isReasonable() const {
        for (int world = 0; world < WORLDS; world++) {
            const Image<R> &c1 = this->s1->r[world];
            const Image<R> &c2 = this->s2->r[world];
            if (c1.width < c2.width || c1.height < c2.height) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int world) {
        const Image<R> &c1 = this->s1->r[world];
        const Image<R> &c2 = this->s2->r[world];
        RectList &res = this->r[world];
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

    static FindImage<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FindImage<WORLDS, R> *obj = memory.allocate<FindImage<WORLDS, R> >();
        obj->setData(data.img1, data.img2);
        return obj;
    }

    virtual ~FindImage() {};
};

template<int WORLDS, typename R> class CopyRectImage: public Transform3<WORLDS, Image<R>, Image<R>, Image<R>, Rect> {
public:
    virtual bool couldBeSolution(const TransformTempl<WORLDS, Image<R> >* target) const {
        return isSameSize<WORLDS, Image<R>, Image<R> >(this->s1->r, target->r);
    }

    virtual bool isReasonable() const {
        if (this->s1 == this->s2) {
            return false;
        }

        for (int world = 0; world < WORLDS; world++) {
            const Image<R>& c2 = this->s2->r[world];
            const Rect c1Rect = this->s1->r[world].getRect();
            const Rect c3 = intersection(intersection(this->s3->r[world], c1Rect), c2.getRect());
            if (!c3.isEmpty() && !(c3 == c1Rect)) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int world) {
        const Image<R>& c1 = this->s1->r[world];
        const int height = c1.height;
        const Image<R>& c2 = this->s2->r[world];
        const Rect c3 = intersection(intersection(this->s3->r[world], c1.getRect()), c2.getRect());
        Image<R> &res = this->r[world];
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

    static CopyRectImage<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CopyRectImage<WORLDS, R> *obj = memory.allocate<CopyRectImage<WORLDS, R> >();
        obj->setData(data.img1, data.img2, data.r1);
        return obj;
    }

    virtual ~CopyRectImage() {};
};

template<int WORLDS, typename R> class CropImage: public Transform2<WORLDS, Image<R>, Image<R>, Rect> {
public:
    virtual bool couldBeSolution(const TransformTempl<WORLDS, Image<R> >* target) const {
        const Image<R> *c1 = this->s1->r;
        const Rect *c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            const Rect r1 = c1[world].getRect();
            const Rect& r2 = c2[world];
            if (r1.x2 - r1.x1 != r2.x2 - r2.x1 || r1.y2 - r1.y2 != r2.y2 - r2.y1) {
                return false;
            }
        }
        return true;
    }

    virtual bool isReasonable() const {
        for (int world = 0; world < WORLDS; world++) {
            const Rect c1 = this->s1->r[world].getRect();
            const Rect c2 = this->s2->r[world];
            const Rect c3 = intersection(c1, c2);
            if (!c3.isEmpty() && !(c3 == c1)) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int world) {
        const Image<R>& c1 = this->s1->r[world];
        const Rect c2 = this->s2->r[world];
        const Rect c3 = intersection(c1.getRect(), c2);
        const int width = c3.x2 - c3.x1;
        const int height = c3.y2 - c3.y1;
        Image<R> &res = this->r[world];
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

    static CropImage<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CropImage<WORLDS, R> *obj = memory.allocate<CropImage<WORLDS, R> >();
        obj->setData(data.img1, data.r1);
        return obj;
    }

    virtual ~CropImage() {};
};

template<int WORLDS, typename R> class ColorChannel: public Transform2<WORLDS, Mono<R>, Image<R>, Col> {
public:
    virtual bool isReasonable() const {
        const Image<R> *c1 = this->s1->r;
        const Col *c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            const col_t col = c2[world];
            if (c1[world].isColor(col)) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int world) {
        const Image<R>& c1 = this->s1->r[world];
        const col_t c2 = this->s2->r[world];
        Mono<R> &res = this->r[world];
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

    static ColorChannel<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        ColorChannel<WORLDS, R> *obj = memory.allocate<ColorChannel<WORLDS, R> >();
        obj->setData(data.img1, data.c1);
        return obj;
    }

    virtual ~ColorChannel() {};
};

template<int WORLDS, typename R> class ReplaceColor: public Transform3<WORLDS, Image<R>, Image<R>, Col, Col> {
public:
    virtual bool couldBeSolution(const TransformTempl<WORLDS, Image<R> >* target) const {
        const Image<R>* imgs = this->s1->r;
        if (!isSameSize<WORLDS, Image<R>, Image<R> >(imgs, target->r)) {
            return false;
        }
        const Col *c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            const col_t col2 = c2[world];
            if (imgs[world].isColor(col2)) {
                return false;
            }
        }
        const Col *c3 = this->s3->r;
        for (int world = 0; world < WORLDS; world++) {
            const col_t col3 = c3[world];
            if (imgs[world].isColor(col3)) {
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
        for (int world = 0; world < WORLDS; world++) {
            const col_t col2 = c2[world];
            const col_t col3 = ensureCol(c3[world]);
            if (col2 != col3 && c1[world].isColor(col2)) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int world) {
        const Image<R>& c1 = this->s1->r[world];
        const col_t c2 = ensureCol(this->s2->r[world]);
        const col_t c3 = ensureCol(this->s3->r[world]);
        Image<R> &res = this->r[world];
        const int height = c1.height;
        res.prepare(c1);
        const R* c1Bitmaps[COLORS];
        c1.decomposeColors(c1Bitmaps);
        uint16_t colors = 0;
        uint16_t mask = 1;
        for (int c = 0; c < COLORS; c++) {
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

    static ReplaceColor<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        ReplaceColor<WORLDS, R> *obj = memory.allocate<ReplaceColor<WORLDS, R> >();
        obj->setData(data.img1, data.c1, data.c2);
        return obj;
    }

    virtual ~ReplaceColor() {};
};

template<int WORLDS, typename R> class ReplaceColorMono: public Transform2<WORLDS, Mono<R>, Mono<R>, Col > {
public:
    virtual void recalc(const int world) {
        const Mono<R>& c1 = this->s1->r[world];
        const col_t c2 = this->s2->r[world];
        if (c1.bitmap) {
            R* res = this->r[world].prepare(c1.width, c1.height, c2);
            memcpy(res, c1.bitmap, c1.height * sizeof(R));
        } else {
            this->r[world].prepareEmpty(c1.width, c1.height, c2);
        }
    }

    static ReplaceColorMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        ReplaceColorMono<WORLDS, R> *obj = memory.allocate<ReplaceColorMono<WORLDS, R> >();
        obj->setData(data.mono1, data.c1);
        return obj;
    }

    virtual ~ReplaceColorMono() {};
};

template<int WORLDS, typename R> class NotBackground: public Transform1<WORLDS, Mono<R>, Image<R> > {
public:
    virtual void recalc(const int world) {
        const Image<R>& c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        R* res = this->r[world].prepare(width, height, c1.guessColor());
        notMask<R>(res, c1.getBackground(), width, height);
    }

    static NotBackground<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        NotBackground<WORLDS, R> *obj = memory.allocate<NotBackground<WORLDS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~NotBackground() {};
};

template<int WORLDS, typename R> class Source3x3: public Source<WORLDS, Mono<R> > {
public:
    Source3x3(const R r1, const R r2, const R r3): Source<WORLDS, Mono<R> >() {
        for (int world = 0; world < WORLDS; world++) {
            Mono<R>* mono = memory.allocate<Mono<R> >();
            mono->setData3x3(r1, r2, r3);
            this->setData(world, mono);
        }
    }
};

template<int WORLDS, typename R> class Square3x3: public Source3x3<WORLDS, R> {
public:
    Square3x3():
        Source3x3<WORLDS, R>(7, 7, 7) {
    }

    virtual ~Square3x3() {};
};

template<int WORLDS, typename R> class EmptySquare3x3: public Source3x3<WORLDS, R> {
public:
    EmptySquare3x3():
        Source3x3<WORLDS, R>(7, 5, 7) {
    }

    virtual ~EmptySquare3x3() {};
};

template<int WORLDS, typename R> class Diamond3x3: public Source3x3<WORLDS, R> {
public:
    Diamond3x3():
        Source3x3<WORLDS, R>(2, 5, 2) {
    }

    virtual ~Diamond3x3() {};
};

template<int WORLDS, typename R> class Cross3x3: public Source3x3<WORLDS, R> {
public:
    Cross3x3():
        Source3x3<WORLDS, R>(2, 7, 2) {
    }

    virtual ~Cross3x3() {};
};

template<int WORLDS, typename R> class Skew3x3: public Source3x3<WORLDS, R> {
public:
    Skew3x3():
        Source3x3<WORLDS, R>(5, 2, 5) {
    }

    virtual ~Skew3x3() {};
};

template<int WORLDS, typename R> class Corners3x3: public Source3x3<WORLDS, R> {
public:
    Corners3x3():
        Source3x3<WORLDS, R>(5, 0, 5) {
    }

    virtual ~Corners3x3() {};
};

template<int WORLDS, typename R> class Horizontal3x3: public Source3x3<WORLDS, R> {
public:
    Horizontal3x3():
        Source3x3<WORLDS, R>(0, 7, 0) {
    }

    virtual ~Horizontal3x3() {};
};

template<int WORLDS, typename R> class Vertical3x3: public Source3x3<WORLDS, R> {
public:
    Vertical3x3():
        Source3x3<WORLDS, R>(2, 2, 2) {
    }

    virtual ~Vertical3x3() {};
};

template<int WORLDS, typename R> class AndMono: public Transform2<WORLDS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<WORLDS, Mono<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
        const col_t col1 = c1.color;
        const col_t col2 = c2.color;
        const num_t width = max(c1.width, c2.width);
        const num_t height = min(c1.height, c2.height);
        col_t col = col1 == col2 ? col1 : -1;
        if (!c1.bitmap || !c2.bitmap) {
            this->r[world].prepareEmpty(width, height, col);
        } else {
            MemState memState = memory.save();
            R* res = this->r[world].prepare(width, height, col);
            this->r[world].bitmap = nullifyIfEmpty<R>(andMask<R>(res,
                c1.bitmap ? c1.bitmap : zeroMask<R>(),
                c2.bitmap ? c2.bitmap : zeroMask<R>(),
                height), height, memState);
        }
    }

    static AndMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        AndMono<WORLDS, R> *obj = memory.allocate<AndMono<WORLDS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~AndMono() {};
};

template<int WORLDS, typename R> class AndNotMono: public Transform2<WORLDS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<WORLDS, Mono<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
        const col_t col1 = c1.color;
        const col_t col2 = c2.color;
        const num_t width = max(c1.width, c2.width);
        const num_t height = c1.height;
        col_t col = col1 == col2 ? col1 : -1;
        if (!c1.bitmap || !c2.bitmap) {
            this->r[world].prepareEmpty(width, height, col);
        } else {
            MemState memState = memory.save();
            R* res = this->r[world].prepare(width, height, col);
            this->r[world].bitmap = nullifyIfEmpty<R>(andNotMask<R>(res,
                c1.bitmap ? c1.bitmap : zeroMask<R>(),
                c2.bitmap ? c2.bitmap : zeroMask<R>(),
                height, c2.height), height, memState);
        }
    }

    static AndNotMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        AndNotMono<WORLDS, R> *obj = memory.allocate<AndNotMono<WORLDS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~AndNotMono() {};
};

template<int WORLDS, typename R> class OrMono: public Transform2<WORLDS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<WORLDS, Mono<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
        const col_t col1 = c1.color;
        const col_t col2 = c2.color;
        const num_t width = max(c1.width, c2.width);
        const num_t height = max(c1.height, c2.height);
        col_t col = col1 == col2 ? col1 : -1;
        MemState memState = memory.save();
        R* res = this->r[world].prepare(width, height, col);
        this->r[world].bitmap = nullifyIfEmpty<R>(orMask<R>(res,
            c1.bitmap ? c1.bitmap : zeroMask<R>(),
            c2.bitmap ? c2.bitmap : zeroMask<R>(),
            c1.height, c2.height), height, memState);
    }

    static OrMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        OrMono<WORLDS, R> *obj = memory.allocate<OrMono<WORLDS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~OrMono() {};
};

template<int WORLDS, typename R> class XorMono: public Transform2<WORLDS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<WORLDS, Mono<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
        const col_t col1 = c1.color;
        const col_t col2 = c2.color;
        const num_t width = max(c1.width, c2.width);
        const num_t height = max(c1.height, c2.height);
        col_t col = col1 == col2 ? col1 : -1;
        if (!c1.bitmap || !c2.bitmap) {
            this->r[world].prepareEmpty(width, height, col);
        } else {
            MemState memState = memory.save();
            R* res = this->r[world].prepare(width, height, col);
            this->r[world].bitmap = nullifyIfEmpty<R>(xorMask<R>(res,
                c1.bitmap ? c1.bitmap : zeroMask<R>(),
                c2.bitmap ? c2.bitmap : zeroMask<R>(),
                c1.height, c2.height), height, memState);
        }
    }

    static XorMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        XorMono<WORLDS, R> *obj = memory.allocate<XorMono<WORLDS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~XorMono() {};
};

template<int WORLDS, typename R> class Negative: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return !dynamic_cast<Negative*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R>& c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        R* res = this->r[world].prepare(c1);
        notMask<R>(res, c1Bitmap ? c1Bitmap : zeroMask<R>(), width, height);
    }

    static Negative<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Negative<WORLDS, R> *obj = memory.allocate<Negative<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Negative() {};
};

template<int WORLDS, typename R> class Dilation: public Transform1<WORLDS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        return (prev | (cur << 1) | (cur >> 1) | next) &~ cur;
    }

public:
    virtual void recalc(const int world) {
        this->r[world].localFilter(this->s1->r[world], kernel);
    }

    static Dilation<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Dilation<WORLDS, R> *obj = memory.allocate<Dilation<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Dilation() {};
};

template<int WORLDS, typename R> class Dilation2: public Transform1<WORLDS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        const R v = prev | cur | next;
        return ((v << 1) | v | (v >> 1)) &~ cur;
    }

public:
    virtual void recalc(const int world) {
        this->r[world].localFilter(this->s1->r[world], kernel);
    }

    static Dilation2<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Dilation2<WORLDS, R> *obj = memory.allocate<Dilation2<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Dilation2() {};
};

template<int WORLDS, typename R> class Erosion: public Transform1<WORLDS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        return prev & (cur >> 1) & (cur << 1) & next;
    }

public:
    virtual void recalc(const int world) {
        this->r[world].localFilter2(this->s1->r[world], kernel);
    }

    static Erosion<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Erosion<WORLDS, R> *obj = memory.allocate<Erosion<WORLDS, R> >();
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

template<int WORLDS, typename R> class VerticalFlip;
template<int WORLDS, typename R> class RotateLeft;
template<int WORLDS, typename R> class RotateRight;
template<int WORLDS, typename R> class Rotate180;

template<int WORLDS, typename R> class HorizontalFlip: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<HorizontalFlip<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<VerticalFlip<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<RotateLeft<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<RotateRight<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<Rotate180<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            for (int y = 0; y < height; y++) {
                res[y] = reverseBits<R>(c1Bitmap[y], width);
            }
        }
    }

    static HorizontalFlip<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        HorizontalFlip<WORLDS, R> *obj = memory.allocate<HorizontalFlip<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~HorizontalFlip() {};
};

template<int WORLDS, typename R> class VerticalFlip: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<HorizontalFlip<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<VerticalFlip<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<RotateLeft<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<RotateRight<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<Rotate180<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            int height1 = height - 1;
            for (int y = 0; y <= height1; y++) {
                res[y] = c1Bitmap[height1 - y];
            }
        }
    }

    static VerticalFlip<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        VerticalFlip<WORLDS, R> *obj = memory.allocate<VerticalFlip<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~VerticalFlip() {};
};

template<int WORLDS, typename R> class RotateLeft: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<RotateLeft<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<RotateRight<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<Rotate180<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(height, width, c1.color);
        } else {
            R *res = this->r[world].prepare(height, width, c1.color);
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

    static RotateLeft<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RotateLeft<WORLDS, R> *obj = memory.allocate<RotateLeft<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~RotateLeft() {};
};

template<int WORLDS, typename R> class RotateRight: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<RotateLeft<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<RotateRight<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<Rotate180<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(height, width, c1.color);
        } else {
            R *res = this->r[world].prepare(height, width, c1.color);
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

    static RotateRight<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RotateRight<WORLDS, R> *obj = memory.allocate<RotateRight<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~RotateRight() {};
};

template<int WORLDS, typename R> class Rotate180: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<HorizontalFlip<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<VerticalFlip<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<RotateLeft<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<RotateRight<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<Rotate180<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            int height1 = height - 1;
            for (int y = 0; y < height; y++) {
                res[y] = reverseBits<R>(c1Bitmap[height1 - y], width);
            }
        }
    }

    static Rotate180<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Rotate180<WORLDS, R> *obj = memory.allocate<Rotate180<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Rotate180() {};
};

template<int WORLDS, typename R> class CycleUp;

template<int WORLDS, typename R> class CycleDown: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<CycleUp<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            if (height > 0) {
                res[0] = c1Bitmap[height - 1];
                memcpy(res + 1, c1Bitmap, (height - 1) * sizeof(R));
            }
        }
    }

    static CycleDown<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CycleDown<WORLDS, R> *obj = memory.allocate<CycleDown<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~CycleDown() {};
};

template<int WORLDS, typename R> class CycleUp: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<CycleDown<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            if (height > 0) {
                res[height - 1] = c1Bitmap[0];
                memcpy(res, c1Bitmap + 1, (height - 1) * sizeof(R));
            }
        }
    }

    static CycleUp<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CycleUp<WORLDS, R> *obj = memory.allocate<CycleUp<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~CycleUp() {};
};

template<int WORLDS, typename R> class CycleRight;

template<int WORLDS, typename R> class CycleLeft: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<CycleUp<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<CycleDown<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<CycleRight<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            const num_t width1 = width - 1;
            for (int y = 0; y < height; y++) {
                const R val = c1Bitmap[y];
                res[y] = (val >> 1) | ((val & 1) << width1);
            }
        }
    }

    static CycleLeft<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CycleLeft<WORLDS, R> *obj = memory.allocate<CycleLeft<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~CycleLeft() {};
};

template<int WORLDS, typename R> class CycleRight: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<CycleUp<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<CycleDown<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<CycleLeft<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            const num_t width1 = width - 1;
            const R mask = bitmask<R>(width);
            for (int y = 0; y < height; y++) {
                const R val = c1Bitmap[y];
                res[y] = ((val << 1) & mask) | (val >> width1);
            }
        }
    }

    static CycleRight<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CycleRight<WORLDS, R> *obj = memory.allocate<CycleRight<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~CycleRight() {};
};

template<int WORLDS, typename R> class MoveDown: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            if (height > 0) {
                res[0] = 0;
                memcpy(res + 1, c1Bitmap, (height - 1) * sizeof(R));
            }
        }
    }

    static MoveDown<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MoveDown<WORLDS, R> *obj = memory.allocate<MoveDown<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveDown() {};
};

template<int WORLDS, typename R> class MoveUp: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            if (height > 0) {
                res[height - 1] = 0;
                memcpy(res, c1Bitmap + 1, (height - 1) * sizeof(R));
            }
        }
    }

    static MoveUp<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MoveUp<WORLDS, R> *obj = memory.allocate<MoveUp<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveUp() {};
};

template<int WORLDS, typename R> class MoveLeft: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R>& c1 = this->s1->r[world];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            for (int y = 0; y < height; y++) {
                res[y] = (c1Bitmap[y] >> 1);
            }
        }
    }

    static MoveLeft<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MoveLeft<WORLDS, R> *obj = memory.allocate<MoveLeft<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveLeft() {};
};

template<int WORLDS, typename R> class MoveRight: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R>& c1 = this->s1->r[world];
        const int width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            const R mask = bitmask<R>(width);
            for (int y = 0; y < height; y++) {
                res[y] = (c1Bitmap[y] << 1) & mask;
            }
        }
    }

    static MoveRight<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MoveRight<WORLDS, R> *obj = memory.allocate<MoveRight<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveRight() {};
};

template<int WORLDS, typename R> class MoveDownEnlarge: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<MoveUp<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<MoveLeft<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<MoveRight<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<MoveDown<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1.width, height + 1, c1.color);
        } else {
            R *res = this->r[world].prepare(c1.width, height + 1, c1.color);
            res[0] = 0;
            memcpy(res + 1, c1Bitmap, height * sizeof(R));
        }
    }

    static MoveDownEnlarge<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MoveDownEnlarge<WORLDS, R> *obj = memory.allocate<MoveDownEnlarge<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveDownEnlarge() {};
};

template<int WORLDS, typename R> class MoveRightEnlarge: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<MoveUp<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<MoveLeft<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<MoveRight<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<MoveDown<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<MoveDownEnlarge<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R>& c1 = this->s1->r[world];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1.width + 1, height, c1.color);
        } else {
            R *res = this->r[world].prepare(c1.width + 1, height, c1.color);
            for (int y = 0; y < height; y++) {
                res[y] = (c1Bitmap[y] << 1);
            }
        }
    }

    static MoveRightEnlarge<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MoveRightEnlarge<WORLDS, R> *obj = memory.allocate<MoveRightEnlarge<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MoveRightEnlarge() {};
};

template<int WORLDS, typename R> class LineDown: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            R cur = 0;
            for (int y = 0; y < height; y++) {
                res[y] = cur |= c1Bitmap[y];
            }
        }
    }

    static LineDown<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        LineDown<WORLDS, R> *obj = memory.allocate<LineDown<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~LineDown() {};
};

template<int WORLDS, typename R> class LineRightDown: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const num_t width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
            R cur = 0;
            const R mask = bitmask<R>(width);
            for (int y = 0; y < height; y++) {
                cur |= c1Bitmap[y];
                res[y] = cur;
                cur = ((cur << 1) & mask);
            }
        }
    }

    static LineRightDown<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        LineRightDown<WORLDS, R> *obj = memory.allocate<LineRightDown<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~LineRightDown() {};
};

template<int WORLDS, typename R> class Isolated;

template<int WORLDS, typename R> class IsolatedHV: public Transform1<WORLDS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        return cur & ~(prev | next | (cur >> 1) | (cur << 1)); 
    }

public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<Isolated<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<IsolatedHV<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        this->r[world].localFilter2(this->s1->r[world], kernel);
    }

    static IsolatedHV<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        IsolatedHV<WORLDS, R> *obj = memory.allocate<IsolatedHV<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~IsolatedHV() {};
};

template<int WORLDS, typename R> class Isolated: public Transform1<WORLDS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        const R vert = cur | prev | next;
        return cur & ~(prev | next | (vert >> 1) | (vert << 1)); 
    }

public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<Isolated<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<IsolatedHV<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        this->r[world].localFilter2(this->s1->r[world], kernel);
    }

    static Isolated<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Isolated<WORLDS, R> *obj = memory.allocate<Isolated<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~Isolated() {};
};

template<int WORLDS, typename R> class BaloonsUp: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<BaloonsUp<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const int width = c1.width;
        const int height = c1.height;
        if (!c1.bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            uint8_t histogram[width];
            const R *c1Bitmap = c1.bitmap;
            R *res = this->r[world].prepare(c1);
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

    static BaloonsUp<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        BaloonsUp<WORLDS, R> *obj = memory.allocate<BaloonsUp<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~BaloonsUp() {};
};

template<int WORLDS, typename R> class Find3x3: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<Isolated<WORLDS, R>*>(this->s1) &&
            !dynamic_cast<Find3x3<WORLDS, R>*>(this->s1);
    }
};

template<int WORLDS, typename R> class FindSquare3x3: public Find3x3<WORLDS, R>  {
    static R kernel(R prev, R cur, R next) {
        const R vert = cur & prev & next;
        return vert & (vert >> 1) & (vert << 1); 
    }

public:
    virtual void recalc(const int world) {
        this->r[world].localFilter2(this->s1->r[world], kernel);
    }

    static FindSquare3x3<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FindSquare3x3<WORLDS, R> *obj = memory.allocate<FindSquare3x3<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindSquare3x3() {};
};

template<int WORLDS, typename R> class FindEmptySquare3x3: public Transform1<WORLDS, Mono<R>, Mono<R> > {
    static R kernel(R prev, R cur, R next) {
        const R vert = prev & cur & next;
        return prev & ~cur & next & (vert >> 1) & (vert << 1); 
    }

public:
    virtual void recalc(const int world) {
        this->r[world].localFilter2(this->s1->r[world], kernel);
    }

    static FindEmptySquare3x3<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FindEmptySquare3x3<WORLDS, R> *obj = memory.allocate<FindEmptySquare3x3<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindEmptySquare3x3() {};
};

template<int WORLDS, typename R> class FindDiamond3x3: public Find3x3<WORLDS, R> {
    static R kernel(R prev, R cur, R next) {
        return prev & ~cur & next & (cur >> 1) & (cur << 1); 
    }

public:
    virtual void recalc(const int world) {
        this->r[world].localFilter2(this->s1->r[world], kernel);
    }

    static FindDiamond3x3<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FindDiamond3x3<WORLDS, R> *obj = memory.allocate<FindDiamond3x3<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindDiamond3x3() {};
};

template<int WORLDS, typename R> class FindCross3x3: public Find3x3<WORLDS, R> {
    static R kernel(R prev, R cur, R next) {
        return prev & cur & next & (cur >> 1) & (cur << 1); 
    }

public:
    virtual void recalc(const int world) {
        this->r[world].localFilter2(this->s1->r[world], kernel);
    }

    static FindCross3x3<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FindCross3x3<WORLDS, R> *obj = memory.allocate<FindCross3x3<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindCross3x3() {};
};

template<int WORLDS, typename R> class FindSkew3x3: public Find3x3<WORLDS, R> {
    static R kernel(R prev, R cur, R next) {
        const R vert = prev & ~cur & next;
        return ~prev & cur & ~next & (vert >> 1) & (vert << 1); 
    }

public:
    virtual void recalc(const int world) {
        this->r[world].localFilter2(this->s1->r[world], kernel);
    }

    static FindSkew3x3<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FindSkew3x3<WORLDS, R> *obj = memory.allocate<FindSkew3x3<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindSkew3x3() {};
};

template<int WORLDS, typename R> class CompleteSquare2x2: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const int width = c1.width;
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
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

    static CompleteSquare2x2<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CompleteSquare2x2<WORLDS, R> *obj = memory.allocate<CompleteSquare2x2<WORLDS, R> >();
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

template<int WORLDS, typename R> class BoundsWhite: public Transform1<WORLDS, Rect, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        this->r[world] = getWhiteRect<R>(c1.bitmap, c1.height);
    }

    static BoundsWhite<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        BoundsWhite<WORLDS, R> *obj = memory.allocate<BoundsWhite<WORLDS, R> >();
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

template<int WORLDS, typename R> class TrimBlack: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return
            !dynamic_cast<TrimBlack<WORLDS, R>*>(this->s1);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        trimBlack<R>(this->r[world], c1.bitmap, c1.height, c1.color);
    }

    static TrimBlack<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        TrimBlack<WORLDS, R> *obj = memory.allocate<TrimBlack<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~TrimBlack() {};
};

template<int WORLDS, typename R> class ConstImage: public Transform2<WORLDS, Image<R>, Rect, Col> {
public:
    virtual bool isReasonable() const {
        const Rect* c1 = this->s1->r;
        const Col* c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            if (!c1[world].isEmpty() || c2[world] < 0) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int world) {
        const Rect c1 = this->s1->r[world];
        const col_t c2 = ensureCol(this->s2->r[world]);
        const int width = c1.width();
        const int height = c1.height();
        Image<R> &img = this->r[world];
        img.prepare(width, height);

        const R mask = bitmask<R>(width);
        R* res = memory.allocate<R>(height);
        for (int y = 0; y < height; y++) {
            res[y] = mask;
        }

        img.colors = (((uint16_t)1) << c2);
    }

    static ConstImage<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        ConstImage<WORLDS, R> *obj = memory.allocate<ConstImage<WORLDS, R> >();
        obj->setData(data.r1, data.c1);
        return obj;
    }

    virtual ~ConstImage() {};
};

template<int WORLDS, typename R> class BlackMono: public Transform1<WORLDS, Mono<R>, Rect> {
public:
    virtual bool isReasonable() const {
        const Rect* c1 = this->s1->r;
        for (int world = 0; world < WORLDS; world++) {
            if (!c1[world].isEmpty()) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int world) {
        const Rect c1 = this->s1->r[world];
        this->r[world].prepareEmpty(c1.width(), c1.height(), -1);
    }

    static BlackMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        BlackMono<WORLDS, R> *obj = memory.allocate<BlackMono<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~BlackMono() {};
};

template<int WORLDS, typename R> class WhiteMono: public Transform1<WORLDS, Mono<R>, Rect> {
public:
    virtual bool isReasonable() const {
        const Rect* c1 = this->s1->r;
        for (int world = 0; world < WORLDS; world++) {
            if (!c1[world].isEmpty()) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int world) {
        const Rect c1 = this->s1->r[world];
        const int width = c1.width();
        const int height = c1.height();
        R* res = this->r[world].prepare(width, height, -1);
        const R mask = bitmask<R>(width);
        for (int y = 0; y < height; y++) {
            res[y] = mask;
        }
    }

    static WhiteMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        WhiteMono<WORLDS, R> *obj = memory.allocate<WhiteMono<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~WhiteMono() {};
};

template<int WORLDS, typename R> class GetColorAt: public Transform2<WORLDS, Col, Image<R>, Pos> {
public:
    virtual bool isReasonable() const {
        const Image<R>* c1 = this->s1->r;
        const Pos* c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            int x = c2->x;
            int y = c2->y;
            if (x < 0 || y < 0 || x >= c1[world].width || y >= c1[world].height) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int world) {
        const Image<R>* c1 = this->s1->r;
        const Pos* c2 = this->s2->r;
        int x = c2->x;
        int y = c2->y;
        this->r[world].v = -1;
        forColors(c1) {
            if ((bitmap[y] >> x) & 1) {
                this->r[world].v = currentColor;
                break;
            }
        }
    }

    static GetColorAt<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        GetColorAt<WORLDS, R> *obj = memory.allocate<GetColorAt<WORLDS, R> >();
        obj->setData(data.img1, data.p1);
        return obj;
    }

    virtual ~GetColorAt() {};
};

template<int WORLDS, typename R> class StripesH: public Transform2<WORLDS, Mono<R>, Rect, Col> {
public:
    virtual void recalc(const int world) {
        const Rect c1 = this->s1->r[world];
        const col_t c2 = this->s2->r[world];
        const int width = c1.width();
        const int height = c1.height();
        R* res = this->r[world].prepare(width, height, c2);
        R mask = bitmask<R>(width);
        memset(res, 0, height * sizeof(R));
        for (int y = 0; y < height; y += 2) {
            res[y] = mask;
        }
    }

    static StripesH<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        StripesH<WORLDS, R> *obj = memory.allocate<StripesH<WORLDS, R> >();
        obj->setData(data.r1, data.c1);
        return obj;
    }

    virtual ~StripesH() {};
};

template<int WORLDS, typename R> class StripesV: public Transform2<WORLDS, Mono<R>, Rect, Col> {
public:
    virtual void recalc(const int world) {
        const Rect c1 = this->s1->r[world];
        const col_t c2 = this->s2->r[world];
        const int width = c1.width();
        const int height = c1.height();
        R* res = this->r[world].prepare(width, height, c2);
        R mask = 0;
        for (int x = 0; x < width; x += 2) {
            mask <<= 2;
            mask++;
        }
        for (int y = 0; y < height; y++) {
            res[y] = mask;
        }
    }

    static StripesV<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        StripesV<WORLDS, R> *obj = memory.allocate<StripesV<WORLDS, R> >();
        obj->setData(data.r1, data.c1);
        return obj;
    }

    virtual ~StripesV() {};
};

template<int WORLDS, typename R> void monoToImage(Image<R> &img, const Mono<R> &c1, const col_t col) {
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

template<int WORLDS, typename R> class MonoToImageOriginalColor: public Transform1<WORLDS, Image<R>, Mono<R> >  {
public:
    virtual bool isReasonable() const {
        const Mono<R>* c1 = this->s1->r;
        for (int world = 0; world < WORLDS; world++) {
            if (c1[world].bitmap && c1[world].color > 0) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const col_t col = ensureCol(c1.color);
        Image<R> &img = this->r[world];
        monoToImage<WORLDS, R>(img, c1, col);
    }

    static MonoToImageOriginalColor<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MonoToImageOriginalColor<WORLDS, R> *obj = memory.allocate<MonoToImageOriginalColor<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~MonoToImageOriginalColor() {};
};

template<int WORLDS, typename R> class MonoToImage: public Transform2<WORLDS, Image<R>, Mono<R>, Col>  {
public:
    virtual bool isReasonable() const {
        const Mono<R>* c1 = this->s1->r;
        const Col* col = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            if (c1[world].bitmap && ((col_t)col[world]) > 0) {
                return true;
            }
        }
        return false;
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const col_t col = this->s2->r[world];
        Image<R> &img = this->r[world];
        monoToImage<WORLDS, R>(img, c1, col);
    }

    static MonoToImage<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MonoToImage<WORLDS, R> *obj = memory.allocate<MonoToImage<WORLDS, R> >();
        obj->setData(data.mono1, data.c1);
        return obj;
    }

    virtual ~MonoToImage() {};
};

template<int WORLDS, typename R> class BoundsMono: public Transform1<WORLDS, Rect, Mono<R> > {
public:
    virtual void recalc(const int world) {
        this->r[world] = this->s1->r[world].getRect();
    }

    static BoundsMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        BoundsMono<WORLDS, R> *obj = memory.allocate<BoundsMono<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~BoundsMono() {};
};

template<int WORLDS, typename R> class BoundsImage: public Transform1<WORLDS, Rect, Image<R> > {
public:
    virtual void recalc(const int world) {
        this->r[world] = this->s1->r[world].getRect();
    }

    static BoundsImage<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        BoundsImage<WORLDS, R> *obj = memory.allocate<BoundsImage<WORLDS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~BoundsImage() {};
};

template<int WORLDS, typename R> class OriginalColor: public Transform1<WORLDS, Col, Mono<R> > {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].color;
    }

    static OriginalColor<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        OriginalColor<WORLDS, R> *obj = memory.allocate<OriginalColor<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~OriginalColor() {};
};

template<int WORLDS, typename R> class RectWidth: public Transform1<WORLDS, Num, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].width();
    }

    static RectWidth<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectWidth<WORLDS, R> *obj = memory.allocate<RectWidth<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectWidth() {};
};

template<int WORLDS, typename R> class RectHeight: public Transform1<WORLDS, Num, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].height();
    }

    static RectHeight<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectHeight<WORLDS, R> *obj = memory.allocate<RectHeight<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectHeight() {};
};

template<int WORLDS, typename R> class RectX1: public Transform1<WORLDS, Num, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].x1;
    }

    static RectX1<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectX1<WORLDS, R> *obj = memory.allocate<RectX1<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectX1() {};
};

template<int WORLDS, typename R> class RectY1: public Transform1<WORLDS, Num, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].y1;
    }

    static RectY1<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectY1<WORLDS, R> *obj = memory.allocate<RectY1<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectY1() {};
};

template<int WORLDS, typename R> class RectX2: public Transform1<WORLDS, Num, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].x2;
    }

    static RectX2<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectX2<WORLDS, R> *obj = memory.allocate<RectX2<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectX2() {};
};

template<int WORLDS, typename R> class RectY2: public Transform1<WORLDS, Num, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].y2;
    }

    static RectY2<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectY2<WORLDS, R> *obj = memory.allocate<RectY2<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectY2() {};
};

template<int WORLDS, typename R> class RectX2M1: public Transform1<WORLDS, Num, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].x2 - 1;
    }

    static RectX2M1<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectX2M1<WORLDS, R> *obj = memory.allocate<RectX2M1<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectX2M1() {};
};

template<int WORLDS, typename R> class RectY2M1: public Transform1<WORLDS, Num, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].y2 - 1;
    }

    static RectY2M1<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectY2M1<WORLDS, R> *obj = memory.allocate<RectY2M1<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectY2M1() {};
};

template<int WORLDS, typename R> class CornerTL: public Transform1<WORLDS, Pos, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].x = this->s1->r[world].x1;
        this->r[world].y = this->s1->r[world].y1;
    }

    static CornerTL<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CornerTL<WORLDS, R> *obj = memory.allocate<CornerTL<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~CornerTL() {};
};

template<int WORLDS, typename R> class CornerTR: public Transform1<WORLDS, Pos, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].x = this->s1->r[world].x2 - 1;
        this->r[world].y = this->s1->r[world].y1;
    }

    static CornerTR<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CornerTR<WORLDS, R> *obj = memory.allocate<CornerTR<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~CornerTR() {};
};

template<int WORLDS, typename R> class CornerBL: public Transform1<WORLDS, Pos, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].x = this->s1->r[world].x1;
        this->r[world].y = this->s1->r[world].y2 - 1;
    }

    static CornerBL<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CornerBL<WORLDS, R> *obj = memory.allocate<CornerBL<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~CornerBL() {};
};

template<int WORLDS, typename R> class CornerBR: public Transform1<WORLDS, Pos, Rect> {
public:
    virtual void recalc(const int world) {
        this->r[world].x = this->s1->r[world].x2 - 1;
        this->r[world].y = this->s1->r[world].y2 - 1;
    }

    static CornerBR<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CornerBR<WORLDS, R> *obj = memory.allocate<CornerBR<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~CornerBR() {};
};

template<int WORLDS, typename R> class RectCenter: public Transform1<WORLDS, Pos, Rect> {
public:
    virtual void recalc(const int world) {
        const Rect rect = this->s1->r[world];
        this->r[world].x = (rect.x1 + rect.x2) >> 1;
        this->r[world].y = (rect.y1 + rect.y2) >> 1;
    }

    static RectCenter<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectCenter<WORLDS, R> *obj = memory.allocate<RectCenter<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~RectCenter() {};
};

template<int WORLDS, typename R> class Minus: public Transform2<WORLDS, Num, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v - this->s2->r[world].v;
    }

    static Minus<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Minus<WORLDS, R> *obj = memory.allocate<Minus<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Minus() {};
};

template<int WORLDS, typename R> class Plus: public Transform2<WORLDS, Num, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v + this->s2->r[world].v;
    }

    static Plus<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Plus<WORLDS, R> *obj = memory.allocate<Plus<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Plus() {};
};

template<int WORLDS, typename R> class Divide: public Transform2<WORLDS, Num, Num, Num> {
public:
    virtual void recalc(const int world) {
        const num_t b = this->s2->r[world].v;
        this->r[world].v = b > 0 ? this->s1->r[world].v / b : 64;
    }

    static Divide<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Divide<WORLDS, R> *obj = memory.allocate<Divide<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Divide() {};
};

template<int WORLDS, typename R> class Reminder: public Transform2<WORLDS, Num, Num, Num> {
public:
    virtual void recalc(const int world) {
        const num_t b = this->s2->r[world].v;
        this->r[world].v = b > 0 ? this->s1->r[world].v % b : 0;
    }

    static Reminder<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Reminder<WORLDS, R> *obj = memory.allocate<Reminder<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Reminder() {};
};

template<int WORLDS, typename R> class Multiply: public Transform2<WORLDS, Num, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v * this->s2->r[world].v;
    }

    static Multiply<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Multiply<WORLDS, R> *obj = memory.allocate<Multiply<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Multiply() {};
};

template<int WORLDS, typename R> class Min: public Transform2<WORLDS, Num, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = min(this->s1->r[world].v, this->s2->r[world].v);
    }

    static Min<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Min<WORLDS, R> *obj = memory.allocate<Min<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Min() {};
};

template<int WORLDS, typename R> class Max: public Transform2<WORLDS, Num, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = max(this->s1->r[world].v, this->s2->r[world].v);
    }

    static Max<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Max<WORLDS, R> *obj = memory.allocate<Max<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Max() {};
};

template<int WORLDS, typename R> class Divisible: public Transform2<WORLDS, Bool, Num, Num> {
public:
    virtual void recalc(const int world) {
        const num_t b = this->s2->r[world].v;
        this->r[world].v = b && this->s1->r[world].v % b == 0;
    }

    static Divisible<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Divisible<WORLDS, R> *obj = memory.allocate<Divisible<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Divisible() {};
};

template<int WORLDS, typename R> class Equals: public Transform2<WORLDS, Bool, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v == this->s2->r[world].v;
    }

    static Equals<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Equals<WORLDS, R> *obj = memory.allocate<Equals<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Equals() {};
};

template<int WORLDS, typename R> class Greater: public Transform2<WORLDS, Bool, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v > this->s2->r[world].v;
    }

    static Greater<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Greater<WORLDS, R> *obj = memory.allocate<Greater<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Greater() {};
};

template<int WORLDS, typename R> class Smaller: public Transform2<WORLDS, Bool, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v < this->s2->r[world].v;
    }

    static Smaller<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Smaller<WORLDS, R> *obj = memory.allocate<Smaller<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~Smaller() {};
};

template<int WORLDS, typename R> class NotEquals: public Transform2<WORLDS, Bool, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v != this->s2->r[world].v;
    }

    static NotEquals<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        NotEquals<WORLDS, R> *obj = memory.allocate<NotEquals<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~NotEquals() {};
};

template<int WORLDS, typename R> class GreaterOrEquals: public Transform2<WORLDS, Bool, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v >= this->s2->r[world].v;
    }

    static GreaterOrEquals<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        GreaterOrEquals<WORLDS, R> *obj = memory.allocate<GreaterOrEquals<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~GreaterOrEquals() {};
};

template<int WORLDS, typename R> class SmallerOrEquals: public Transform2<WORLDS, Bool, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v <= this->s2->r[world].v;
    }

    static SmallerOrEquals<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        SmallerOrEquals<WORLDS, R> *obj = memory.allocate<SmallerOrEquals<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~SmallerOrEquals() {};
};

template<int WORLDS, typename R> class EqualsCol: public Transform2<WORLDS, Bool, Col, Col> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v == this->s2->r[world].v;
    }

    static EqualsCol<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        EqualsCol<WORLDS, R> *obj = memory.allocate<EqualsCol<WORLDS, R> >();
        obj->setData(data.c1, data.c2);
        return obj;
    }

    virtual ~EqualsCol() {};
};

template<int WORLDS, typename R> class NotEqualsCol: public Transform2<WORLDS, Bool, Col, Col> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v != this->s2->r[world].v;
    }

    static NotEqualsCol<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        NotEqualsCol<WORLDS, R> *obj = memory.allocate<NotEqualsCol<WORLDS, R> >();
        obj->setData(data.c1, data.c2);
        return obj;
    }

    virtual ~NotEqualsCol() {};
};

template<int WORLDS, typename R> class Not: public Transform1<WORLDS, Bool, Bool> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = !this->s1->r[world].v;
    }

    static Not<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Not<WORLDS, R> *obj = memory.allocate<Not<WORLDS, R> >();
        obj->setData(data.b1);
        return obj;
    }

    virtual ~Not() {};
};

template<int WORLDS, typename R> class And: public Transform2<WORLDS, Bool, Bool, Bool> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v && this->s2->r[world].v;
    }

    static And<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        And<WORLDS, R> *obj = memory.allocate<And<WORLDS, R> >();
        obj->setData(data.b1, data.b2);
        return obj;
    }

    virtual ~And() {};
};

template<int WORLDS, typename R> class AndNot: public Transform2<WORLDS, Bool, Bool, Bool> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v && !this->s2->r[world].v;
    }

    static AndNot<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        AndNot<WORLDS, R> *obj = memory.allocate<AndNot<WORLDS, R> >();
        obj->setData(data.b1, data.b2);
        return obj;
    }

    virtual ~AndNot() {};
};

template<int WORLDS, typename R> class Or: public Transform2<WORLDS, Bool, Bool, Bool> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v || this->s2->r[world].v;
    }

    static Or<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Or<WORLDS, R> *obj = memory.allocate<Or<WORLDS, R> >();
        obj->setData(data.b1, data.b2);
        return obj;
    }

    virtual ~Or() {};
};

template<int WORLDS, typename R> class Xor: public Transform2<WORLDS, Bool, Bool, Bool> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v ^ this->s2->r[world].v;
    }

    static Xor<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        Xor<WORLDS, R> *obj = memory.allocate<Xor<WORLDS, R> >();
        obj->setData(data.b1, data.b2);
        return obj;
    }

    virtual ~Xor() {};
};

template<int WORLDS, typename R> class IfElseNum: public Transform3<WORLDS, Num, Bool, Num, Num> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v ? this->s2->r[world].v : this->s3->r[world].v;
    }

    static IfElseNum<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        IfElseNum<WORLDS, R> *obj = memory.allocate<IfElseNum<WORLDS, R> >();
        obj->setData(data.b1, data.n1, data.n2);
        return obj;
    }

    virtual ~IfElseNum() {};
};

template<int WORLDS, typename R> class IfElseCol: public Transform3<WORLDS, Col, Bool, Col, Col> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].v ? this->s2->r[world].v : this->s3->r[world].v;
    }

    static IfElseCol<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        IfElseCol<WORLDS, R> *obj = memory.allocate<IfElseCol<WORLDS, R> >();
        obj->setData(data.b1, data.c1, data.c2);
        return obj;
    }

    virtual ~IfElseCol() {};
};

template<int WORLDS, typename R> class IfElseMono: public Transform3<WORLDS, Mono<R>, Bool, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        this->r[world] = this->s1->r[world].v ? this->s2->r[world] : this->s3->r[world];
    }

    static IfElseMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        IfElseMono<WORLDS, R> *obj = memory.allocate<IfElseMono<WORLDS, R> >();
        obj->setData(data.b1, data.mono1, data.mono2);
        return obj;
    }

    virtual ~IfElseMono() {};
};

template<int WORLDS, typename R> class IfElseImage: public Transform3<WORLDS, Image<R>, Bool, Image<R>, Image<R> > {
public:
    virtual void recalc(const int world) {
        this->r[world] = this->s1->r[world].v ? this->s2->r[world] : this->s3->r[world];
    }

    static IfElseImage<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        IfElseImage<WORLDS, R> *obj = memory.allocate<IfElseImage<WORLDS, R> >();
        obj->setData(data.b1, data.img1, data.img2);
        return obj;
    }

    virtual ~IfElseImage() {};
};



template<int WORLDS, typename R> class DivideBase: public Transform3<WORLDS, Num, Num, Num, Num> {
public:
    virtual bool isReasonable() const {
        for (int world = 0; world < WORLDS; world++) {
            const num_t a = this->s2->r[world].v;
            const num_t b = this->s3->r[world].v;
            if (a <= 0 || b < 0 || b >= a) {
                return false;
            }
        }
        return true;
    }
};

template<int WORLDS, typename R> class DivideW: public Transform3<WORLDS, Rect, Rect, Num, Num> {
public:
    virtual bool isReasonable() const {
        for (int world = 0; world < WORLDS; world++) {
            const num_t width = this->s1->r[world].width();
            const num_t a = this->s2->r[world].v;
            const num_t b = this->s3->r[world].v;
            if (a <= 0 || b < 0 || b >= a || a + a >= width + 1 || (width % a != 0 && (width - 1) % a != 0 && (width + 1) % a != 0)) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int world) {
        const Rect rect = this->s1->r[world];
        const num_t a = this->s2->r[world].v;
        const num_t b = this->s3->r[world].v;
        Rect &res = this->r[world];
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

    static DivideW<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        DivideW<WORLDS, R> *obj = memory.allocate<DivideW<WORLDS, R> >();
        obj->setData(data.r1, data.n1, data.n2);
        return obj;
    }

    virtual ~DivideW() {};
};

template<int WORLDS, typename R> class DivideH: public Transform3<WORLDS, Rect, Rect, Num, Num> {
public:
    virtual bool isReasonable() const {
        for (int world = 0; world < WORLDS; world++) {
            const num_t height = this->s1->r[world].height();
            const num_t a = this->s2->r[world].v;
            const num_t b = this->s3->r[world].v;
            if (a <= 0 || b < 0 || b >= a || a + a >= height + 1 || (height % a != 0 && (height - 1) % a != 0 && (height + 1) % a != 0)) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int world) {
        const Rect rect = this->s1->r[world];
        const num_t a = this->s2->r[world].v;
        const num_t b = this->s3->r[world].v;
        Rect &res = this->r[world];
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

    static DivideH<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        DivideH<WORLDS, R> *obj = memory.allocate<DivideH<WORLDS, R> >();
        obj->setData(data.r1, data.n1, data.n2);
        return obj;
    }

    virtual ~DivideH() {};
};

template<int WORLDS, typename R> class PosXY: public Transform2<WORLDS, Pos, Num, Num> {
public:
    virtual bool isReasonable() const {
        for (int world = 0; world < WORLDS; world++) {
            if (this->s1->r[world].v < 0 || this->s2->r[world].v < 0) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int world) {
        this->r[world].x = this->s1->r[world].v;
        this->r[world].y = this->s2->r[world].v;
    }

    static PosXY<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PosXY<WORLDS, R> *obj = memory.allocate<PosXY<WORLDS, R> >();
        obj->setData(data.n1, data.n2);
        return obj;
    }

    virtual ~PosXY() {};
};

template<int WORLDS, typename R> class PosX: public Transform1<WORLDS, Num, Pos> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].x;
    }

    static PosX<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PosX<WORLDS, R> *obj = memory.allocate<PosX<WORLDS, R> >();
        obj->setData(data.p1);
        return obj;
    }

    virtual ~PosX() {};
};

template<int WORLDS, typename R> class PosY: public Transform1<WORLDS, Num, Pos> {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].y;
    }

    static PosY<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PosY<WORLDS, R> *obj = memory.allocate<PosY<WORLDS, R> >();
        obj->setData(data.p1);
        return obj;
    }

    virtual ~PosY() {};
};

template<int WORLDS, typename R> class RectPosPos: public Transform2<WORLDS, Rect, Pos, Pos> {
public:
    virtual void recalc(const int world) {
        Rect &res = this->r[world];
        const num_t x1 = this->s1->r[world].x;
        const num_t y1 = this->s1->r[world].y;
        const num_t x2 = this->s2->r[world].x;
        const num_t y2 = this->s2->r[world].y;
        res.x1 = min(x1, x2);
        res.y1 = min(y1, y2);
        res.x2 = max(x1, x2) + 1;
        res.y2 = max(y1, y2) + 1;
    }

    static RectPosPos<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectPosPos<WORLDS, R> *obj = memory.allocate<RectPosPos<WORLDS, R> >();
        obj->setData(data.p1, data.p2);
        return obj;
    }

    virtual ~RectPosPos() {};
};

template<int WORLDS, typename R> class EnlargeRectByOne: public Transform1<WORLDS, Rect, Rect> {
public:
    virtual void recalc(const int world) {
        const Rect r1 = this->s1->r[world];
        Rect &res = this->r[world];
        res.x1 = r1.x1 - 1;
        res.y1 = r1.y1 - 1;
        res.x2 = r1.x2 + 1;
        res.y2 = r1.y2 + 1;
    }

    static EnlargeRectByOne<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        EnlargeRectByOne<WORLDS, R> *obj = memory.allocate<EnlargeRectByOne<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~EnlargeRectByOne() {};
};

template<int WORLDS, typename R> class ShrinkRectByOne: public Transform1<WORLDS, Rect, Rect> {
public:
    virtual void recalc(const int world) {
        const Rect r1 = this->s1->r[world];
        Rect &res = this->r[world];
        res.x1 = r1.x1 + 1;
        res.y1 = r1.y1 + 1;
        res.x2 = max((int)res.x1, r1.x2 - 1);
        res.y2 = max((int)res.y1, r1.y2 - 1);
    }

    static ShrinkRectByOne<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        ShrinkRectByOne<WORLDS, R> *obj = memory.allocate<ShrinkRectByOne<WORLDS, R> >();
        obj->setData(data.r1);
        return obj;
    }

    virtual ~ShrinkRectByOne() {};
};

template<int WORLDS, typename R> class MostPopularColor: public Transform1<WORLDS, Col, Image<R> > {
public:
    uint16_t constColors;

    MostPopularColor(): constColors(1) {
    }

    virtual void recalc(const int world) {
        const Image<R> *img = &this->s1->r[world];
        int maxCount = 0;
        col_t col = 0;
        forColors(img) {
            if ((constColors >> currentColor) & 1) {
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
            if (count > maxCount) {
                maxCount = count;
                col = currentColor;
            }
        }
        this->r[world].v = col;
    }

    static MostPopularColor<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MostPopularColor<WORLDS, R> *obj = memory.allocate<MostPopularColor<WORLDS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~MostPopularColor() {};
};

template<int WORLDS, typename R> class SecondPopularColor: public Transform1<WORLDS, Col, Image<R> > {
public:
    uint16_t constColors;

    SecondPopularColor(): constColors(1) {
    }

    virtual void recalc(const int world) {
        const Image<R> *img = &this->s1->r[world];
        int maxCount = 0, maxCount2 = 0;
        col_t col = 0, col2 = 0;
        forColors(img) {
            if ((constColors >> currentColor) & 1) {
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
            if (count > maxCount) {
                maxCount2 = maxCount;
                col2 = col;
                maxCount = count;
                col = currentColor;
            } else if (count > maxCount2) {
                maxCount2 = count;
                col2 = currentColor;
            }
        }
        this->r[world].v = col2;
    }

    static SecondPopularColor<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        SecondPopularColor<WORLDS, R> *obj = memory.allocate<SecondPopularColor<WORLDS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~SecondPopularColor() {};
};

template<int WORLDS, typename R> class ThirdPopularColor: public Transform1<WORLDS, Col, Image<R> > {
public:
    uint16_t constColors;

    ThirdPopularColor(): constColors(1) {
    }

    virtual void recalc(const int world) {
        const Image<R> *img = &this->s1->r[world];
        int maxCount = 0, maxCount2 = 0, maxCount3 = 0;
        col_t col = 0, col2 = 0, col3 = 0;
        forColors(img) {
            if ((constColors >> currentColor) & 1) {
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
            if (count > maxCount) {
                maxCount3 = maxCount2;
                col3 = col2;
                maxCount2 = maxCount;
                col2 = col;
                maxCount = count;
                col = currentColor;
            } else if (count > maxCount2) {
                maxCount3 = maxCount2;
                col3 = col2;
                maxCount2 = count;
                col2 = currentColor;
            } else if (count > maxCount3) {
                maxCount3 = count;
                col3 = currentColor;
            }
        }
        this->r[world].v = col3;
    }

    static ThirdPopularColor<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        ThirdPopularColor<WORLDS, R> *obj = memory.allocate<ThirdPopularColor<WORLDS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~ThirdPopularColor() {};
};

template<int WORLDS, typename R> class JoinHorizontal: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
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

    static JoinHorizontal<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        JoinHorizontal<WORLDS, R> *obj = memory.allocate<JoinHorizontal<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~JoinHorizontal() {};
};

template<int WORLDS, typename R> class JoinVertical: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1);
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

    static JoinVertical<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        JoinVertical<WORLDS, R> *obj = memory.allocate<JoinVertical<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~JoinVertical() {};
};

template<int WORLDS, typename R> class JoinHorizontal2: public Transform2<WORLDS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
        const int width = max(c1.width, c2.width);
        const int height = min(c1.height, c2.height);
        const R* c1Bitmap = c1.bitmap;
        const R* c2Bitmap = c2.bitmap;
        if (!c1Bitmap || !c2Bitmap) {
            this->r[world].prepareEmpty(width, height, c1.color > 0 ? c1.color : c2.color);
        } else {
            R *res = this->r[world].prepare(width, height, c1.color > 0 ? c1.color : c2.color);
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

    static JoinHorizontal2<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        JoinHorizontal2<WORLDS, R> *obj = memory.allocate<JoinHorizontal2<WORLDS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~JoinHorizontal2() {};
};

template<int WORLDS, typename R> class JoinVertical2: public Transform2<WORLDS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
        const int width = max(c1.width, c2.width);
        const int height = max(c1.height, c2.height);
        const R* c1Bitmap = c1.bitmap;
        const R* c2Bitmap = c2.bitmap;
        if (!c1Bitmap || !c2Bitmap) {
            this->r[world].prepareEmpty(width, height, c1.color > 0 ? c1.color : c2.color);
        } else {
            R *res = this->r[world].prepare(width, height, c1.color > 0 ? c1.color : c2.color);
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

    static JoinVertical2<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        JoinVertical2<WORLDS, R> *obj = memory.allocate<JoinVertical2<WORLDS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~JoinVertical2() {};
};

template<int WORLDS, typename R> class LineHorizontal: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R mask = bitmask<R>(c1.width);
            R *res = this->r[world].prepare(c1);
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

    static LineHorizontal<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        LineHorizontal<WORLDS, R> *obj = memory.allocate<LineHorizontal<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~LineHorizontal() {};
};

template<int WORLDS, typename R> class LineVertical: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const int height = c1.height;
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R mask = 0;
            for (int y = 0; y < height; y++) {
                mask |= c1Bitmap[y];
            }
            R *res = this->r[world].prepare(c1);
            for (int y = 0; y < height; y++) {
                res[y] = mask;
            }
        }
    }

    static LineVertical<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        LineVertical<WORLDS, R> *obj = memory.allocate<LineVertical<WORLDS, R> >();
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


template<int WORLDS, typename R> class FloodFillPos: public Transform2<WORLDS, Mono<R>, Mono<R>, Pos> {
public:
    virtual bool isReasonable() const {
        const Mono<R>* c1 = this->s1->r;
        const Pos* c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            if (c2[world].x < 0 || c2[world].x >= c1[world].width || c2[world].y < 0 || c2[world].y >= c1[world].height) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Pos c2 = this->s2->r[world];
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            c1Bitmap = zeroMask<R>();
        }

        R *res = this->r[world].prepare(c1);
        flood<R>(res, c1Bitmap, c1.width, c1.height, c2.x, c2.y, false);
    }

    static FloodFillPos<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FloodFillPos<WORLDS, R> *obj = memory.allocate<FloodFillPos<WORLDS, R> >();
        obj->setData(data.mono1, data.p1);
        return obj;
    }

    virtual ~FloodFillPos() {};
};

template<int WORLDS, typename R> class FloodFillBorder: public Transform1<WORLDS, Mono<R>, Mono<R> > {
public:
    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const R* c1Bitmap = c1.bitmap;
        if (!c1Bitmap) {
            c1Bitmap = zeroMask<R>();
        }

        R *res = this->r[world].prepare(c1);
        floodBorder<R>(res, c1Bitmap, c1.width, c1.height, false);
    }

    static FloodFillBorder<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FloodFillBorder<WORLDS, R> *obj = memory.allocate<FloodFillBorder<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FloodFillBorder() {};
};

template<int WORLDS, typename R> class FloodFillWhite: public Transform2<WORLDS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        return this->s1 != this->s2 && isSameSize<WORLDS, Mono<R>, Mono<R> >(this->s1->r, this->s2->r);
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
        const int width = c1.width;
        const int height = c1.height;
        const R* c2Bitmap = c2.bitmap;
        if (width != c2.width || height != c2.height || !width || !height || !c2Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            const R* c1Bitmap = c1.bitmap;
            if (!c1Bitmap) {
                c1Bitmap = zeroMask<R>();
            }

            R *res = this->r[world].prepare(c1);
            memcpy(res, c2Bitmap, height * sizeof(R));
            flood2<R>(res, c1Bitmap, width, height, 0, height - 1, false);
        }
    }

    static FloodFillWhite<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FloodFillWhite<WORLDS, R> *obj = memory.allocate<FloodFillWhite<WORLDS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~FloodFillWhite() {};
};

template<int WORLDS, typename R> class StampMono: public Transform2<WORLDS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        const Mono<R>* c1 = this->s1->r;
        const Mono<R>* c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            const int c1Width = c1[world].width;
            const int c1Height = c1[world].height;
            const int c2Width = c2[world].width;
            const int c2Height = c2[world].height;
            const int area2 = c2Width * c2Height;
            if (c1Width < c2Width || c1Height < c2Height ||
                area2 < 2 ||
                !c1[world].bitmap || !c2[world].bitmap) {
                return false;
            }
            const int cnt = countWhite<R>(c1[world].bitmap, c1Height);
            if (cnt < 1 || cnt > 10 || cnt * area2 > c1Width * c1Height) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
        const int c1Width = c1.width;
        const int c1Height = c1.height;
        const int c2Width = c2.width;
        const int c2Height = c2.height;
        const R* c1Bitmap = c1.bitmap;
        const R* c2Bitmap = c2.bitmap;
        if (!c1Width || !c1Height || !c1Bitmap || !c2Bitmap) {
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(c1Width, c1Height, (c1.color <= 0 ? c2.color : c1.color));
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

    static StampMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        StampMono<WORLDS, R> *obj = memory.allocate<StampMono<WORLDS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~StampMono() {};
};

template<int WORLDS, typename R> class FractalMonoMono: public Transform2<WORLDS, Mono<R>, Mono<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        const Mono<R>* c1 = this->s1->r;
        const Mono<R>* c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            const int c1Width = c1[world].width;
            const int c1Height = c1[world].height;
            const int c2Width = c2[world].width;
            const int c2Height = c2[world].height;
            const int width = c1Width * c2Width;
            const int height = c1Height * c2Height;
            if (width < 1 || width > (sizeof(R) << 3) ||
                height < 1 || height > (sizeof(R) << 3) ||
                !c1[world].bitmap || !c2[world].bitmap) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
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
            this->r[world].prepareEmpty(c1);
        } else {
            R *res = this->r[world].prepare(width, height, (c1.color <= 0 ? c2.color : c1.color));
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

    static FractalMonoMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FractalMonoMono<WORLDS, R> *obj = memory.allocate<FractalMonoMono<WORLDS, R> >();
        obj->setData(data.mono1, data.mono2);
        return obj;
    }

    virtual ~FractalMonoMono() {};
};

template<int WORLDS, typename R> class FractalImageMono: public Transform2<WORLDS, Image<R>, Image<R>, Mono<R> > {
public:
    virtual bool isReasonable() const {
        const Image<R>* c1 = this->s1->r;
        const Mono<R>* c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            const int c1Width = c1[world].width;
            const int c1Height = c1[world].height;
            const int c2Width = c2[world].width;
            const int c2Height = c2[world].height;
            const int width = c1Width * c2Width;
            const int height = c1Height * c2Height;
            if (width < 1 || width > (sizeof(R) << 3) ||
                height < 1 || height > (sizeof(R) << 3) ||
                !c2[world].bitmap) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int world) {
        const Image<R> &c1 = this->s1->r[world];
        const Mono<R> &c2 = this->s2->r[world];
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
            this->r[world].prepare(0, 0);
        } else {
            this->r[world].prepare(width, height);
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
            this->r[world].colors = c1.colors | 1;
            this->r[world].createBackground();
        }
    }

    static FractalImageMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FractalImageMono<WORLDS, R> *obj = memory.allocate<FractalImageMono<WORLDS, R> >();
        obj->setData(data.img1, data.mono2);
        return obj;
    }

    virtual ~FractalImageMono() {};
};

template<int WORLDS, typename R> class CropMono: public Transform2<WORLDS, Mono<R>, Mono<R>, Rect> {
public:
    virtual bool isReasonable() const {
        if (dynamic_cast<CropMono<WORLDS, R>*>(this->s1)) {
            return false;
        }

        const Mono<R>* c1 = this->s1->r;
        const Rect* c2 = this->s2->r;
        for (int world = 0; world < WORLDS; world++) {
            const Rect rect = intersection(c1[world].getRect2(), c2[world]);
            if (rect.isEmpty()) {
                return false;
            }
        }
        return true;
    }

    virtual void recalc(const int world) {
        const Mono<R> &c1 = this->s1->r[world];
        const Rect &c2 = this->s2->r[world];
        const Rect rect = intersection(c1.getRect2(), c2);

        const int width = rect.width();
        const int height = rect.height();
        if (rect.isEmpty() || !c1.bitmap) {
            this->r[world].prepareEmpty(0, 0, c1.color);
        } else {
            const R* c1Bitmap = c1.bitmap + rect.y1;
            const R mask = bitmask<R>(width);
            R* res = this->r[world].prepare(width, height, c1.color);
            for (int y = 0; y < height; y++) {
                res[y] = (c1Bitmap[y] >> rect.x1) & mask;
            }
        }
    }

    static CropMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CropMono<WORLDS, R> *obj = memory.allocate<CropMono<WORLDS, R> >();
        obj->setData(data.mono1, data.r1);
        return obj;
    }

    virtual ~CropMono() {};
};

template<int WORLDS, typename R> class FindRectsMono: public Transform1<WORLDS, RectList, Mono<R> > {
public:
    virtual void recalc(const int world) {
        RectList& res = this->r[world];
        res.prepare();
        const Mono<R> &mono = this->s1->r[world];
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
                    if (x2 - x1 <= 1) {
                        x = x2;
                        continue;
                    }
                    const R mask = (((R)1) << x1) | (((R)1) << x2);
                    if (y1 > 0 && (bitmap[y1 - 1] & mask) != (R)0) {
                        x = x2;
                        continue;
                    }
                    int y2 = y1 + 1;
                    while (y2 < height && (bitmap[y2] & mask) == mask) {
                        y2++;
                    }
                    const R range = rangeMask<R>(x1, x2);
                    if (y2 - y1 <= 1 || (bitmap[y2 - 1] & range) != range) {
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

    static FindRectsMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FindRectsMono<WORLDS, R> *obj = memory.allocate<FindRectsMono<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindRectsMono() {};
};

template<int WORLDS, typename R> class FindShapesMono: public Transform1<WORLDS, MonoList<R>, Mono<R> > {
    bool corners;

public:
    FindShapesMono(bool corners = true) {
        this->corners = corners;
    }

    virtual void recalc(const int world) {
        const Mono<R> &mono = this->s1->r[world];
        const R* bitmap = mono.bitmap;
        MonoList<R>& res = this->r[world];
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

    static FindShapesMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FindShapesMono<WORLDS, R> *obj = memory.allocate<FindShapesMono<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindShapesMono() {};
};

template<int WORLDS, typename R> class FindShapesMono2: public FindShapesMono<WORLDS, R> {
public:
    FindShapesMono2():
        FindShapesMono<WORLDS, R>(false) {
    }

    static FindShapesMono2<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        FindShapesMono2<WORLDS, R> *obj = memory.allocate<FindShapesMono2<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }

    virtual ~FindShapesMono2() {};
};

template<int WORLDS, typename R> class ColorsAsMonoList: public Transform1<WORLDS, MonoList<R>, Image<R> > {
public:
    virtual void recalc(const int world) {
        const Image<R> &img = this->s1->r[world];
        const int width = img.width;
        const int height = img.height;
        MonoList<R>& res = this->r[world];
        res.prepare();
        forColors(&img) {
            col_t cur = currentColor;
            if (cur > 0) {
                MonoRect<R> * monoRect = res.newItem();
                monoRect->rect = trimBlack(monoRect->mono, bitmap, height, cur);
            }
        }
    }

    static ColorsAsMonoList<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        ColorsAsMonoList<WORLDS, R> *obj = memory.allocate<ColorsAsMonoList<WORLDS, R> >();
        obj->setData(data.img1);
        return obj;
    }

    virtual ~ColorsAsMonoList() {};
};

template<int WORLDS, class T, class T2, class L> class PickFromList: public Transform1<WORLDS, T, L> {
    virtual void recalc(const int world) {
        ListItem<T2>* item = this->s1->r[world].list;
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
            this->r[world] = *res;
        } else {
            this->r[world] = T::empty();
        }
    }

    virtual int calcScore(const T2& item) const=0;
};

template<int WORLDS, typename R> class MonoListSize: public Transform1<WORLDS, Num, MonoList<R> > {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].size;
    }

    static MonoListSize<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MonoListSize<WORLDS, R> *obj = memory.allocate<MonoListSize<WORLDS, R> >();
        obj->setData(data.monoList);
        return obj;
    }

    virtual ~MonoListSize() {};
};

template<int WORLDS, typename R> class PickLargestMono: public PickFromList<WORLDS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return item.rect.area();
    }

    static PickLargestMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickLargestMono<WORLDS, R> *obj = memory.allocate<PickLargestMono<WORLDS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickSmallestMono: public PickFromList<WORLDS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return -item.rect.area();
    }

    static PickSmallestMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickSmallestMono<WORLDS, R> *obj = memory.allocate<PickSmallestMono<WORLDS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickWhitestMono: public PickFromList<WORLDS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return countWhite<R>(item.mono.bitmap, item.mono.height);
    }

    static PickWhitestMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickWhitestMono<WORLDS, R> *obj = memory.allocate<PickWhitestMono<WORLDS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickLeftMono: public PickFromList<WORLDS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        int score = ((255 - (int)item.rect.x1) << 8) - item.rect.y1;
        return score;
    }

    static PickLeftMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickLeftMono<WORLDS, R> *obj = memory.allocate<PickLeftMono<WORLDS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickRightMono: public PickFromList<WORLDS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return (((int)item.rect.x2) << 8) + item.rect.y1;
    }

    static PickRightMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickRightMono<WORLDS, R> *obj = memory.allocate<PickRightMono<WORLDS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickTopMono: public PickFromList<WORLDS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return ((255 - (int)item.rect.y1) << 8) - item.rect.x1;
    }

    static PickTopMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickTopMono<WORLDS, R> *obj = memory.allocate<PickTopMono<WORLDS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickBottomMono: public PickFromList<WORLDS, Mono<R>, MonoRect<R>, MonoList<R> > {
public:
    virtual int calcScore(const MonoRect<R>& item) const {
        return (((int)item.rect.y2) << 8) + item.rect.x1;
    }

    static PickBottomMono<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickBottomMono<WORLDS, R> *obj = memory.allocate<PickBottomMono<WORLDS, R> >();
        obj->setData(data.monoList);
        return obj;
    }
};

template<int WORLDS, typename R> class MonoListToRectList: public Transform1<WORLDS, RectList, MonoList<R> > {
public:
    virtual void recalc(const int world) {
        const MonoList<R> &monoList = this->s1->r[world];
        RectList& rectList = this->r[world];
        rectList.prepare();
        ListItem<MonoRect<R> >* item = this->s1->r[world].list;
        for(int i = 0; item && i < MAX_LIST_LENGTH; i++) {
            Rect *rect = rectList.newItem();
            *rect = item->val.rect;
            item = item->next;
        }
    }

    static MonoListToRectList<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        MonoListToRectList<WORLDS, R> *obj = memory.allocate<MonoListToRectList<WORLDS, R> >();
        obj->setData(data.monoList);
        return obj;
    }

    virtual ~MonoListToRectList() {};
};

template<int WORLDS, typename R> class RectListSize: public Transform1<WORLDS, Num, RectList > {
public:
    virtual void recalc(const int world) {
        this->r[world].v = this->s1->r[world].size;
    }

    static RectListSize<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        RectListSize<WORLDS, R> *obj = memory.allocate<RectListSize<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }

    virtual ~RectListSize() {};
};

template<int WORLDS, typename R> class PickLargestRect: public PickFromList<WORLDS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& item) const {
        return item.area();
    }

    static PickLargestRect<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickLargestRect<WORLDS, R> *obj = memory.allocate<PickLargestRect<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickSmallestRect: public PickFromList<WORLDS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& item) const {
        return -item.area();
    }

    static PickSmallestRect<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickSmallestRect<WORLDS, R> *obj = memory.allocate<PickSmallestRect<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickLeftRect: public PickFromList<WORLDS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& rect) const {
        return ((255 - (int)rect.x1) << 8) - rect.y1;
    }

    static PickLeftRect<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickLeftRect<WORLDS, R> *obj = memory.allocate<PickLeftRect<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickRightRect: public PickFromList<WORLDS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& rect) const {
        return (((int)rect.x2) << 8) + rect.y1;
    }

    static PickRightRect<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickRightRect<WORLDS, R> *obj = memory.allocate<PickRightRect<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickTopRect: public PickFromList<WORLDS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& rect) const {
        return ((255 - (int)rect.y1) << 8) - rect.x1;
    }

    static PickTopRect<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickTopRect<WORLDS, R> *obj = memory.allocate<PickTopRect<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int WORLDS, typename R> class PickBottomRect: public PickFromList<WORLDS, Rect, Rect, RectList > {
public:
    virtual int calcScore(const Rect& rect) const {
        return (((int)rect.y2) << 8) + rect.x1;
    }

    static PickBottomRect<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        PickBottomRect<WORLDS, R> *obj = memory.allocate<PickBottomRect<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int WORLDS, class T, class T2, class L> class FilterList: public Transform1<WORLDS, L, L> {
    virtual void recalc(const int world) {
        L& res = this->r[world];
        res.prepare();
        ListItem<T2 >* item = this->s1->r[world].list;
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

template<int WORLDS, typename R> class KeepNotPointsRect: public FilterList<WORLDS, Rect, Rect, RectList > {
public:
    virtual bool accept(const Rect& item) const {
        return item.width() > 1 || item.height() > 1;
    }    
    
    static KeepNotPointsRect<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        KeepNotPointsRect<WORLDS, R> *obj = memory.allocate<KeepNotPointsRect<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }    
};

template<int WORLDS, typename R> class KeepHorizontalLinesRect: public FilterList<WORLDS, Rect, Rect, RectList > {
public:
    virtual bool accept(const Rect& item) const {
        return item.width() > 1 || item.height() == 1;
    }

    static KeepHorizontalLinesRect<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        KeepHorizontalLinesRect<WORLDS, R> *obj = memory.allocate<KeepHorizontalLinesRect<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int WORLDS, typename R> class KeepVerticalLinesRect: public FilterList<WORLDS, Rect, Rect, RectList > {
public:
    virtual bool accept(const Rect& item) const {
        return item.width() == 1 || item.height() > 1;
    }

    static KeepVerticalLinesRect<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        KeepVerticalLinesRect<WORLDS, R> *obj = memory.allocate<KeepVerticalLinesRect<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int WORLDS, typename R> class KeepSquaresRect: public FilterList<WORLDS, Rect, Rect, RectList > {
public:
    virtual bool accept(const Rect& item) const {
        return item.width() == item.height();
    }

    static KeepSquaresRect<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        KeepSquaresRect<WORLDS, R> *obj = memory.allocate<KeepSquaresRect<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};

template<int WORLDS, typename R> class InflateRects: public FilterList<WORLDS, Rect, Rect, RectList > {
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

    static InflateRects<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        InflateRects<WORLDS, R> *obj = memory.allocate<InflateRects<WORLDS, R> >();
        obj->setData(data.rectList);
        return obj;
    }
};



template<int WORLDS, typename R> class CountWhite: public Transform1<WORLDS, Num, Mono<R> >  {
public:
    virtual void recalc(const int world) {
        this->r[world].v = countWhite<R>(this->s1->r[world].bitmap, this->s1->r[world].height);
    }

    static CountWhite<WORLDS, R>* create(TestData<WORLDS, R> &data) {
        CountWhite<WORLDS, R> *obj = memory.allocate<CountWhite<WORLDS, R> >();
        obj->setData(data.mono1);
        return obj;
    }
};



class PartialGoal: public Hasheable {
public:
    virtual bool foundIdentical(Item *obj)=0;

    virtual bool isGoal() {
        return true;
    }
};

template<int WORLDS, typename R, class V> class PartialGoalParam: public PartialGoal {
public:
    TransformTempl<WORLDS, V>* goal;

    PartialGoalParam<WORLDS, R, V>(): goal(NULL) {
    }

    void setGoal(TransformTempl<WORLDS, V>* goal) {
        this->goal = goal;
        goal->recalcAll();
    }

    virtual long hash() const {
        return goal->hash();
    }

    virtual bool matches(const Item *obj) const {
        return goal->matches(obj);
    }
};

template<int WORLDS, typename R, class FORWARD, class BACKWARD> class TransformGoal: public PartialGoalParam<WORLDS, R, Mono<R> > {
    PartialGoalParam<WORLDS, R, Mono<R> >* target;

public:
    void setTarget(PartialGoalParam<WORLDS, R, Mono<R> >* target) {
        this->target = target;
        TransformTempl<WORLDS, Mono<R> >* dest = target->goal;
        this->setGoal(this->createBackwardTrans(dest));
    }

    virtual bool foundIdentical(Item *src) {
        TransformTempl<WORLDS, Mono<R> >* src2 = dynamic_cast<TransformTempl<WORLDS, Mono<R> >*>(src);
        if (src2) {
            /*cout << "FOUND IDENTICAL " << typeid(*src2).name() << " " << typeid(*this).name() << endl;
            cout << src2->hash() << " " << this->hash() << " " << this->goal->hash() << endl;*/
            TransformTempl<WORLDS, Mono<R> >* dest = createForwardTrans(src2);
            //cout << dest->hash() << " " << target->goal->hash() << endl;
            target->foundIdentical(dest);
        }
        return true;
    }

    TransformTempl<WORLDS, Mono<R> >* createForwardTrans(TransformTempl<WORLDS, Mono<R> >* src) {
        FORWARD* trans = memory.allocate<FORWARD>();
        trans->setData(src);
        trans->recalcAll();
        return trans;
    }

    TransformTempl<WORLDS, Mono<R> >* createBackwardTrans(TransformTempl<WORLDS, Mono<R> >* dest) {
        BACKWARD* trans = memory.allocate<BACKWARD>();
        trans->setData(dest);
        trans->recalcAll();
        return trans;
    }
};

template<int WORLDS, typename R> class Combiner: public PartialGoalParam<WORLDS, R, Image<R> > {
protected:
    TransformTempl<WORLDS, Mono<R> >* layers[COLORS + 3];
    TransformTempl<WORLDS, Col>* mostPopularCol;
    TransformTempl<WORLDS, Col>* secondPopularCol;
    TransformTempl<WORLDS, Col>* thirdPopularCol;

    TransformTempl<WORLDS, Col>* getColor(int color) const {
        if (color == COLORS) {
            return mostPopularCol;
        }
        if (color == COLORS + 1) {
            return secondPopularCol;
        }
        if (color == COLORS + 2) {
            return thirdPopularCol;
        }
        Col* cl = memory.allocate<Col>();
        cl->v = color;
        Source<WORLDS, Col>* col = memory.allocate<Source<WORLDS, Col> >();
        col->setAllData(cl);
        return col;
    }

    bool isReady() const {
        //cout << this->goal << endl;
        for (int world = 0; world < WORLDS; world++) {
            uint16_t colors = this->goal->r[world].colors &~ 1;
            for (int col = 1; col < COLORS; col++) {
                if (layers[col]) {
                    colors &=~ (((uint16_t)1) << col);
                }
            }
            if (layers[COLORS]) {
                colors &=~ (((uint16_t)1) << mostPopularCol->r[world].v);
            }
            if (layers[COLORS + 1]) {
                colors &=~ (((uint16_t)1) << secondPopularCol->r[world].v);
            }
            if (layers[COLORS + 2]) {
                colors &=~ (((uint16_t)1) << thirdPopularCol->r[world].v);
            }
            if (colors != (uint16_t)0) {
                return false;
            }
        }
        return true;
    }

    Combiner<WORLDS, R>():
        mostPopularCol(NULL),
        secondPopularCol(NULL),
        thirdPopularCol(NULL) {
        memset(layers, 0, sizeof(layers[0]) * (COLORS + 3));
    }

public:
    virtual bool foundIdentical(Item *obj) {
        TransformTempl<WORLDS, Image<R> >* trans = dynamic_cast<TransformTempl<WORLDS, Image<R> >*>(obj);
        if (trans) {
            cout << "found1" <<endl;
            throw trans;
        }
        return true;
    }

    virtual void setChannel(int id, TransformTempl<WORLDS, Mono<R> >* trans)=0;
};



template<int WORLDS, typename R> class NegativeGoal:
    public TransformGoal<WORLDS, R, Negative<WORLDS, R>, Negative<WORLDS, R> > {
};

template<int WORLDS, typename R> class HorizontalFlipGoal:
    public TransformGoal<WORLDS, R, HorizontalFlip<WORLDS, R>, HorizontalFlip<WORLDS, R> > {
};

template<int WORLDS, typename R> class VerticalFlipGoal:
    public TransformGoal<WORLDS, R, VerticalFlip<WORLDS, R>, VerticalFlip<WORLDS, R> > {
};

template<int WORLDS, typename R> class RotateLeftGoal:
    public TransformGoal<WORLDS, R, RotateLeft<WORLDS, R>, RotateRight<WORLDS, R> > {
};

template<int WORLDS, typename R> class RotateRightGoal:
    public TransformGoal<WORLDS, R, RotateRight<WORLDS, R>, RotateLeft<WORLDS, R> > {
};

template<int WORLDS, typename R> class Rotate180Goal:
    public TransformGoal<WORLDS, R, Rotate180<WORLDS, R>, Rotate180<WORLDS, R> > {
};

template<int WORLDS, typename R> class CycleDownGoal:
    public TransformGoal<WORLDS, R, CycleDown<WORLDS, R>, CycleUp<WORLDS, R> > {
};

template<int WORLDS, typename R> class CycleUpGoal:
    public TransformGoal<WORLDS, R, CycleUp<WORLDS, R>, CycleDown<WORLDS, R> > {
};

template<int WORLDS, typename R> class CycleLeftGoal:
    public TransformGoal<WORLDS, R, CycleLeft<WORLDS, R>, CycleRight<WORLDS, R> > {
};

template<int WORLDS, typename R> class CycleRightGoal:
    public TransformGoal<WORLDS, R, CycleRight<WORLDS, R>, CycleLeft<WORLDS, R> > {
};


template<int WORLDS, typename R> class ColorChannelGoal: public PartialGoalParam<WORLDS, R, Mono<R> > {
    Combiner<WORLDS, R>* combiner;
    TransformTempl<WORLDS, Col>* col;
    col_t colIn, colOut;
public:
    void setData(Combiner<WORLDS, R>* combiner, col_t colIn, col_t colOut, TransformTempl<WORLDS, Col>* col) {
        this->combiner = combiner;
        this->colIn = colIn;
        this->colOut = colOut;
        this->col = col;
        this->setGoal(this->createBackwardTrans(combiner->goal));
        /*cout << "goal set " << colIn << " " << colOut << " " << this << " " << endl;
        col->print(0);
        this->goal->print(0);
        cout << "combiner goal" <<endl;
        combiner->goal->print(0);
        cout << "end goal" << endl;*/
    }

    virtual bool foundIdentical(Item *obj) {
        /*cout << "identical " << id << endl;
        cout << "goal hash " << this->goal->hash() << endl;
        this->goal->print(0);
        cout << "candidate hash " << obj->hash() << endl;
        ((Transform*)obj)->print(0);
        cout << "equality " << (*this->goal == ((Transform*)obj)) << endl;*/
        //cout << "FOUND IDENTICAL2 " << id << endl;

        //cout << typeid(*obj).name() << " " << combiner << endl;
        combiner->setChannel(colOut, dynamic_cast<TransformTempl<WORLDS, Mono<R> >*>(obj));
        return true;
    }

    TransformTempl<WORLDS, Mono<R> >* createBackwardTrans(TransformTempl<WORLDS, Image<R> >* dest) {
        ColorChannel<WORLDS, R>* channel = memory.allocate<ColorChannel<WORLDS, R> >();
        channel->setData(dest, col);
        channel->recalcAll();

        if (colOut >= COLORS || colIn == colOut) {
            return channel;
        }

        Col * ncol = memory.allocate<Col>(WORLDS);
        for (int world = 0; world < WORLDS; world++) {
            ncol[world].v = colIn;
        }
        Source<WORLDS, Col>* s = memory.allocate<Source<WORLDS, Col> >();
        s->setAllData(ncol);

        ReplaceColorMono<WORLDS, R>* repl = memory.allocate<ReplaceColorMono<WORLDS, R> >();
        repl->setData(channel, s);
        repl->recalcAll();
        return repl;
    }
};

template<int WORLDS, typename R> class ColorChannelCombiner: public Combiner<WORLDS, R> {
    BoundsImage<WORLDS, R>* bounds;

public:
    ColorChannelCombiner<WORLDS, R>():
        Combiner<WORLDS, R> () {
    }

    void setColors(
        TransformTempl<WORLDS, Col>* mostPopularCol,
        TransformTempl<WORLDS, Col>* secondPopularCol,
        TransformTempl<WORLDS, Col>* thirdPopularCol)
    {
        this->bounds = memory.allocate<BoundsImage<WORLDS, R> >();
        bounds->setData(this->goal);
        bounds->recalcAll();
        this->mostPopularCol = mostPopularCol;
        this->secondPopularCol = secondPopularCol;
        this->thirdPopularCol = thirdPopularCol;
    }

    virtual void setChannel(int id, TransformTempl<WORLDS, Mono<R> >* trans) {
        if (this->layers[id]) {
            return;
        }
        //cout << "setChannel " << id << " " << this->mostPopularCol <<  " " << this->secondPopularCol << endl;
        this->layers[id] = trans;
        if (!this->isReady()) {
            return;
        }
        //trans->print(0);
        //trans->print(1);

        //cout << "bounds " <<endl;
        //bounds->print(0);
        /*ConstImage<WORLDS, R> * ci=memory.allocate<ConstImage<WORLDS, R> >();
        ci->setData(bounds, getColor(0));
        ci->recalcAll();*/
        TransformTempl<WORLDS, Image<R> >* combo = NULL;
        for (int col = 1; col < COLORS + 3; col++) {
            if (this->layers[col]) {
                TransformTempl<WORLDS, Col>* color = this->getColor(col);
                if (combo) {
                    OverlayMono<WORLDS, R>* over = memory.allocate<OverlayMono<WORLDS, R> >();
                    over->setData(combo, this->layers[col], color);
                    combo = over;
                } else {
                    MonoToImage<WORLDS, R>* mti = memory.allocate<MonoToImage<WORLDS, R> >();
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
            return;
        }
        cout << "COMBO" << endl;
        /*for (int world = 0; world < WORLDS; world++) {
            cout << "world " << world << endl;
            combo->print(world);
            this->goal->print(world);
        }*/
        if (this->goal->matches(combo)) {
            cout << "found2" <<endl;
            throw combo;
        } else {
            cout << "ERROR unequal" << endl;
            this->goal->print(0);
            combo->print(0);
        }
    }
};

template<int WORLDS, typename R> class OverlayCombiner: public Combiner<WORLDS, R> {
    TransformTempl<WORLDS, Image<R> >* input;
    TransformTempl<WORLDS, Image<R> >* output;

public:
    OverlayCombiner<WORLDS, R>():
        Combiner<WORLDS, R> () {
    }

    bool setData(
        TransformTempl<WORLDS, Col>* mostPopularCol,
        TransformTempl<WORLDS, Col>* secondPopularCol,
        TransformTempl<WORLDS, Col>* thirdPopularCol,
        TransformTempl<WORLDS, Image<R> >* input,
        TransformTempl<WORLDS, Image<R> >* output
    ) {
        this->mostPopularCol = mostPopularCol;
        this->secondPopularCol = secondPopularCol;
        this->thirdPopularCol = thirdPopularCol;
        this->input = input;
        this->output = output;

        ImageDifference<WORLDS, R>* diff = memory.allocate<ImageDifference<WORLDS, R> >();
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

    virtual void setChannel(int id, TransformTempl<WORLDS, Mono<R> >* trans) {
        this->layers[id] = trans;
        if (!this->isReady()) {
            return;
        }
        /*cout << "delivered channel " << id << endl;
        trans->print(0);*/
        //trans->print(1);

        TransformTempl<WORLDS, Image<R> >* combo = input;
        for (int col = 1; col < COLORS + 3; col++) {
            if (this->layers[col]) {
                TransformTempl<WORLDS, Col>* color = this->getColor(col);
                OverlayMono<WORLDS, R>* over = memory.allocate<OverlayMono<WORLDS, R> >();
                over->setData(combo, this->layers[col], color);
                combo = over;
                combo->recalcAll();
            }
        }
        if (combo->matches(output)) {
            cout << "COMBO" << endl;
            /*for (int world = 0; world < WORLDS; world++) {
                combo->print(world);
                this->goal->print(world);
            }*/
            cout << "found3" <<endl;
            throw combo;
        } else {
            cout << "ERROR: unsuccessful combo" << endl;
            cout << combo->hash() << " " << output->hash() << endl;
            for (int world = 0; world < WORLDS; world++) {
                cout << "world " << world << endl;
                combo->print(world);
                output->print(world);
            }
            cout<< "<end>" << endl;
            cout << "input" << endl;
            input->print(0);
            for (int col = 1; col < COLORS + 3; col++) {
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
    }
};

template<int WORLDS, typename R> class CropCombiner: public Item {
    TransformTempl<WORLDS, Image<R> >* input;
    TransformTempl<WORLDS, Image<R> >* output;
    TransformTempl<WORLDS, RectList >* rects;

public:
    CropCombiner<WORLDS, R>() {
    }

    virtual bool isGoal() {
        return true;
    }

    bool setDataAndAddGoals(
        TransformTempl<WORLDS, Image<R> >* input,
        TransformTempl<WORLDS, Image<R> >* output,
        TransformTempl<WORLDS, RectList >* rects,
        HashSet &set
    ) {
        this->input = input;
        this->output = output;
        this->rects = rects;

        ListItem<Rect>* pos[WORLDS];
        int world;
        for (world = 0; world < WORLDS; world++) {
            pos[world] = rects->r[world].list;
        }
        int max = 0;
        MemState state = memory.save();
        Source<WORLDS, Rect> *rect = memory.allocate<Source<WORLDS, Rect> >();
        do {
            for (world = 0; world < WORLDS; world++) {
                rect->setData(world, &pos[world]->val);
            }

            set.addGoalAt(this, rect->hash());

            for (world = 0; world < WORLDS; world++) {
                pos[world] = pos[world]->next;
                if (pos[world] != NULL) {
                    break;
                }
                pos[world] = rects->r[world].list;
            }
            max++;
        } while(world < WORLDS && max < 1000);
        memory.restore(state);

        return true;
    }

    virtual bool matches(const Item *obj) const {
        const TransformTempl<WORLDS, Rect>* rect = dynamic_cast<const TransformTempl<WORLDS, Rect>*>(obj);
        if (rect == NULL) {
            return false;
        }
        for (int world = 0; world < WORLDS; world++) {
            if (!rects->r[world].contains(rect->r[world])) {
                return false;
            }
        }
        return true;
    }

    virtual bool foundIdentical(Item *obj) {
        TransformTempl<WORLDS, Rect>* rect = dynamic_cast<TransformTempl<WORLDS, Rect>*>(obj);
        if (rect == NULL) {
            return true;
        }
        CropImage<WORLDS, R>* combo = memory.allocate<CropImage<WORLDS, R> >();
        combo->setData(input, rect);
        combo->recalcAll();
        if (combo->matches(output)) {
            cout << "COMBO" << endl;
            /*for (int world = 0; world < WORLDS; world++) {
                combo->print(world);
                this->goal->print(world);
            }*/
            cout << "found4" <<endl;
            throw combo;
        } else {
            cout << "ERROR: unsuccessful combo 2" << endl;
            cout << combo->hash() << " " << output->hash() << endl;
            for (int world = 0; world < WORLDS; world++) {
                cout << "world " << world << endl;
                input->print(world);
                rect->print(world);
                combo->print(world);
                output->print(world);
            }
            cout<< "<end>" << endl;
        }
        return true;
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

template<int WORLDS, typename R> Image<R>* randomImage(int width1, const int height1) {
    int width = rand() % (width1 + 1);
    int height = rand() % (height1 + 1);
    Image<R> *img = memory.allocate<Image<R> >(WORLDS);

    for (int world = 0; world < WORLDS; world++) {
        const int col1 = 1 + rand() % (COLORS - 3);
        const int col2 = col1 + 1 + rand() % (COLORS - 2 - col1);
        const int col3 = col2 + 1 + rand() % (COLORS - 1 - col2);

        new (img + world) Image<R>();
        img[world].prepare(width, height);
        img[world].colors = 1 | (1 << col1) | (1 << col2) | (1 << col3);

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
        img[world].createBackground();

        if (!img[world].verify()) {
            cout << "error in random image, world " << world << endl;
            img[world].printBitmaps();
            throw "error in random image";
        }
    }
    return img;
}

template<int WORLDS> Num* randomNum() {
    Num * num = memory.allocate<Num>(WORLDS);
    for (int world = 0; world < WORLDS; world++) {
        num[world].v = rand() % 30;
    }
    return num;
}

template<int WORLDS> Col* randomColor() {
    Col * col = memory.allocate<Col>(WORLDS);
    for (int world = 0; world < WORLDS; world++) {
        col[world].v = rand() % (COLORS + 1) - 1;
    }
    return col;
}

template<int WORLDS, typename R> Mono<R>* randomMono(const int width1, const int height1) {
    int width = rand() % (width1 + 1);
    int height = rand() % (height1 + 1);
    Mono<R> * mono = memory.allocate<Mono<R> >(WORLDS);
    for (int world = 0; world < WORLDS; world++) {
        col_t col = rand() % (COLORS + 1) - 1;
        new (mono + world) Mono<R>();
        if (rand() % 10 != 0) {
            R* dest = mono[world].prepare(width, height, col);
            R* bitmap = randomBitmap<R>(width, height);
            memcpy(dest, bitmap, height * sizeof(R));
        } else {
            mono[world].prepareEmpty(width, height, col);
        }

        if (!mono[world].verify()) {
            cout << "error in random mono " << world << endl;
            throw "error in random mono";
        }
    }
    return mono;
}

template<int WORLDS> Pos* randomPos(const int width, const int height) {
    Pos *pos = memory.allocate<Pos>(WORLDS);
    for (int world = 0; world < WORLDS; world++) {
        pos[world].x = width ? rand() % width : 0;
        pos[world].y = height ? rand() % height : 0;
    }
    return pos;
}

template<int WORLDS> Rect* randomRect(const int width, const int height) {
    Rect *r = memory.allocate<Rect>(WORLDS);
    for (int world = 0; world < WORLDS; world++) {
        r[world].x1 = width ? rand() % width : 0;
        r[world].x2 = r[world].x1 + rand() % (width - r[world].x1 + 1);
        r[world].y1 = height ? rand() % height : 0;
        r[world].y2 = r[world].y1 + rand() % (height - r[world].y1 + 1);
    }
    return r;
}

template<int WORLDS> Bool* randomBool() {
    Bool *b = memory.allocate<Bool>(WORLDS);
    for (int world = 0; world < WORLDS; world++) {
        b[world].v = (rand() & 1) == 1;
    }
    return b;
}


template<int WORLDS, typename R> struct TestData {
    TransformTempl<WORLDS, Image<R> >* img1;
    TransformTempl<WORLDS, Image<R> >* img2;
    TransformTempl<WORLDS, Mono<R> >* mono1;
    TransformTempl<WORLDS, Mono<R> >* mono2;
    TransformTempl<WORLDS, Num>* n1;
    TransformTempl<WORLDS, Num>* n2;
    TransformTempl<WORLDS, Num>* n3;
    TransformTempl<WORLDS, Col>* c1;
    TransformTempl<WORLDS, Col>* c2;
    TransformTempl<WORLDS, Pos>* p1;
    TransformTempl<WORLDS, Pos>* p2;
    TransformTempl<WORLDS, Rect>* r1;
    TransformTempl<WORLDS, Rect>* r2;
    TransformTempl<WORLDS, Bool>* b1;
    TransformTempl<WORLDS, Bool>* b2;
    TransformTempl<WORLDS, MonoList<R> >* monoList;
    TransformTempl<WORLDS, RectList >* rectList;
};

template<int WORLDS, class T, typename R>bool test(std::string descr, T* (*create)(TestData<WORLDS, R> &data), const int width, const int height) {
    cout << descr << endl;

    TestData<WORLDS, R> d;

    long lastHash = 0;
    bool hashDiffs = false;
    for (int i = 0; i < 5000; i++) {
        Image<R>* limg1 = randomImage<WORLDS, R>(width, height);
        d.img1 = memory.allocate<Source<WORLDS, Image<R> > >();
        d.img1->setAllData(limg1);
        Image<R>* limg2 = randomImage<WORLDS, R>(width, height);
        d.img2 = memory.allocate<Source<WORLDS, Image<R> > >();
        d.img2->setAllData(limg2);
        Rect* lr1 = randomRect<WORLDS>(width, height);
        d.r1 = memory.allocate<Source<WORLDS, Rect> >();
        d.r1->setAllData(lr1);
        Rect* lr2 = randomRect<WORLDS>(width, height);
        d.r2 = memory.allocate<Source<WORLDS, Rect> >();
        d.r2->setAllData(lr2);
        Mono<R>* lmono1 = randomMono<WORLDS, R>(width, height);
        d.mono1 = memory.allocate<Source<WORLDS, Mono<R> > >();
        d.mono1->setAllData(lmono1);
        Mono<R>* lmono2 = randomMono<WORLDS, R>(width, height);
        d.mono2 = memory.allocate<Source<WORLDS, Mono<R> > >();
        d.mono2->setAllData(lmono2);
        MonoList<R>* lmonoList = memory.allocate<MonoList<R> >();
        lmonoList->prepare();
        MonoRect<R> *mr1 = lmonoList->newItem();
        mr1->mono = *lmono1;
        mr1->rect = *lr1;
        MonoRect<R> *mr2 = lmonoList->newItem();
        mr2->mono = *lmono2;
        mr2->rect = *lr2;
        d.monoList = memory.allocate<Source<WORLDS, MonoList<R> > >();
        d.monoList->setAllData(lmonoList);

        Num *lnum1 = randomNum<WORLDS>();
        d.n1 = memory.allocate<Source<WORLDS, Num> >();
        d.n1->setAllData(lnum1);
        Num *lnum2 = randomNum<WORLDS>();
        d.n2 = memory.allocate<Source<WORLDS, Num> >();
        d.n2->setAllData(lnum2);
        Num *lnum3 = randomNum<WORLDS>();
        d.n3 = memory.allocate<Source<WORLDS, Num> >();
        d.n3->setAllData(lnum3);
        Col *lcol1 = randomColor<WORLDS>();
        d.c1 = memory.allocate<Source<WORLDS, Col> >();
        d.c1->setAllData(lcol1);
        Col *lcol2 = randomColor<WORLDS>();
        d.c2 = memory.allocate<Source<WORLDS, Col> >();
        d.c2->setAllData(lcol2);
        Pos *lpos1 = randomPos<WORLDS>(width, height);
        d.p1 = memory.allocate<Source<WORLDS, Pos> >();
        d.p1->setAllData(lpos1);
        Pos *lpos2 = randomPos<WORLDS>(width, height);
        d.p2 = memory.allocate<Source<WORLDS, Pos> >();
        d.p2->setAllData(lpos2);
        Bool* lb1 = randomBool<WORLDS>();
        d.b1 = memory.allocate<Source<WORLDS, Bool> >();
        d.b1->setAllData(lb1);
        Bool* lb2 = randomBool<WORLDS>();
        d.b2 = memory.allocate<Source<WORLDS, Bool> >();
        d.b2->setAllData(lb2);
        RectList* lrectList = memory.allocate<RectList>();
        lrectList->prepare();
        *lrectList->newItem() = *lr1;
        *lrectList->newItem() = *lr2;
        d.rectList = memory.allocate<Source<WORLDS, RectList> >();
        d.rectList->setAllData(lrectList);

        T* oper = create(d);
        for (int world = 0; world < WORLDS; world++) {
            oper->Transform::recalcWithAncestors(world);
            if (!oper->r[world].verify()) {
                cout << "ERROR " << world << endl;
                //oper->r[world].print();
                limg1->printBitmaps();
                //cout << "aaa";
                //limg2->printBitmaps();
                //lmono1->print();
                oper->r[world].print();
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
            d.mono1->r[WORLDS-1].print();
            oper->r[WORLDS-1].print();
        }*/
    }
    if (!hashDiffs) {
        cout << "ERROR constant hash" << endl;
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

#define TEST(Oper) test<WORLDS, Oper<WORLDS, R>, R>(#Oper, Oper<WORLDS, R>::create, width, height);
//#define TEST(Oper) test1<Oper<1, uint16_t> >(#Oper, Oper<1, uint16_t>::create, width, height);
#define TEST_FIG(Oper) {\
        cout << #Oper << endl; \
        Oper<WORLDS, R> *oper = memory.allocate<Oper<WORLDS, R> >(); \
        oper->verify(); \
    }

template<int WORLDS, typename R> void testAll(int width, const int height) {
    cout << endl << endl << "Tests for " << width << "x" << height <<
        " worlds " << WORLDS << " size " << (sizeof(R) << 3) << endl;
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

    virtual bool solve(int64_t maxTime = CLOCKS_PER_SEC * (int64_t)20) {
        return false;
    }

    virtual bool confirmSolution() const {
        return false;
    }

    virtual void print() const {
    }

    virtual std::string getOutputString() const {
        return "";
    }

    virtual ~Task() {
    }
};

#define forEach(V, var, queue) \
    bool var##_new = queue->firstInGeneration == NULL; \
    for (TransformTempl<WORLDS, V>* var = queue->first; \
        var && var != queue->lastInGeneration->next; \
        (var = var->next), \
          (var##_new |= (var == queue->firstInGeneration)), \
          checkTime())

#define forAll(V, var, queue) \
    const TransformTempl<WORLDS, V>* var##_last = queue->last; \
    for (TransformTempl<WORLDS, V>* var = queue->first; \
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
            Type<WORLDS, R> *obj = memory.allocate<Type<WORLDS, R> >(); \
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
            Type<WORLDS, R> *obj = memory.allocate<Type<WORLDS, R> >(); \
            obj->setData(__VA_ARGS__); \
            saveStat1(Type)\
            if (!obj->isReasonable() || !obj->couldBeSolution(output) || addObject<V>(queue, obj) != obj) { \
                memory.restore(save); \
            }\
            saveStat2(Type); /*saveDeb(#Type " ok");*/ \
        }
#define newObject2(obj, Type, queue, V, ...) \
        TransformTempl<WORLDS, V> *obj;\
        { /*saveDeb(#Type);*/\
            checkTime(); /*cout << #Type << endl;*/ \
            const MemState save = memory.save(); \
            Type<WORLDS, R>* obj2 = memory.allocate<Type<WORLDS, R> >(); \
            obj2->setData(__VA_ARGS__); \
            saveStat1(Type)\
            TransformTempl<WORLDS, V> *obj3 = addObject<V>(queue, obj2); \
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

template<int WORLDS, typename R> class TaskParameterized: public Task {
public:
    std::string id;
    Image<R>** inputImages;
    Image<R>** outputImages;
    int inputSize;
    Source<WORLDS, Image<R> >* input;
    Source<WORLDS, Image<R> >* output;
    int testSize;
    Image<R>** testInput;
    Image<R>* foundSolution;
    Image<R>** testOutput;

    Source<WORLDS, Num> * nums[11];

    HashSet *set;
    Queue<TransformTempl<WORLDS, Bool> > *boolQueue;
    Queue<TransformTempl<WORLDS, Num> > *numQueue;
    Queue<TransformTempl<WORLDS, Col> > *colQueue;
    Queue<TransformTempl<WORLDS, Pos> > *posQueue;
    Queue<TransformTempl<WORLDS, Rect> > *rectQueue;
    Queue<TransformTempl<WORLDS, Mono<R> > > *monoQueue;
    Queue<TransformTempl<WORLDS, Image<R> > > *imageQueue;
    Queue<TransformTempl<WORLDS, MonoList<R> > > *monoListQueue;
    Queue<TransformTempl<WORLDS, RectList > > *rectListQueue;

    int64_t end;

    #ifdef DEBUG
        std::map<std::string, Counter> statistics;
    #endif

    void checkTime() {
        static int32_t counter = 100000;
        if ((--counter) > 0) {
            counter = 100000;
            if (clock() > end) {
                throw "End of time";
            }
        }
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

    Source<WORLDS, Image<R> >* makeSource(Image<R>** images) const {
        Source<WORLDS, Image<R> > *source = memory.allocate<Source<WORLDS, Image<R> > >();
        for (int i = 0; i < WORLDS; i++) {
            source->r[i] = *images[i];
        }
        return source;
    }

    TaskParameterized<WORLDS, R>(std::string id, JsonArray* json, bool loadSolutions) {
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
        this->bestOutputString = getOutputString();
    }

    template<class T>TransformTempl<WORLDS, T>* addObject(Queue<TransformTempl<WORLDS, T> >* queue, TransformTempl<WORLDS, T> *obj) {
        obj->recalcAll();
        TransformTempl<WORLDS, T>* obj2 = set->addIfAbsent<TransformTempl<WORLDS, T> >(obj);
        if (obj2 != obj) {
            return obj2;
        }
        #ifdef DEBUG
            if (!obj->verify()) {
                cout << "ERROR for object " << typeid(*obj).name() << endl;
                for (int world = 0; world < WORLDS; world++) {
                    cout << "World " << world << endl;
                    obj->print(world);
                }
                throw "error";
            }
        #endif

        queue->add(obj);
        //obj->print(0);
        /*cout << "hash " << obj->hash() << endl;
        for (int world = 0; world < WORLDS; world++) {
            cout << "World " << world << endl;
            obj->print(world);
        }
        cout << endl;*/

        return obj;
    }

    uint16_t getUsedColors() const {
        uint16_t colors = 1;
        for (int world = 0; world < WORLDS; world++) {
            colors |= input->r[world].colors;
            colors |= output->r[world].colors;
        }
        for (int i = 0; i < testSize; i++) {
            colors |= testInput[i]->colors;
        }
        return colors;
    }

    template<class T, typename V> Source<WORLDS, T>* addConstant(Queue<TransformTempl<WORLDS, T> > *queue, V value) {
        T* b1 = memory.allocate<T>();
        b1->v = value;
        Source<WORLDS, T>* b2 = memory.allocate<Source<WORLDS, T> >();
        b2->setAllData(b1);
        if (queue) {
            addObject<T>(queue, b2);
        }
        return b2;
    }

    #define addMonoTransformer(T) {\
            T<WORLDS, R>* mono = memory.allocate<T<WORLDS, R> >();\
            mono->setTarget(goal);\
            set->addGoal(mono); \
        }

    void addMonoGoal(PartialGoalParam<WORLDS, R, Mono<R> >* goal) {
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

    bool isColorEverywhereDefined(TransformTempl<WORLDS, Col>* obj) {
        if (!obj) {
            return false;
        }
        for (int world = 0; world < WORLDS; world++) {
            if (obj->r[world].v <= 0) {
                return false;
            }
        }
        return true;
    }

    void addMonoListDerivatives(TransformTempl<WORLDS, MonoList<R> >* list) {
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

    void addConstants() {
        //memory.print();
        ColorChannelCombiner<WORLDS, R> *combiner = memory.allocate<ColorChannelCombiner<WORLDS, R> >();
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
                Source<WORLDS, Rect>* src = memory.allocate<Source<WORLDS, Rect> >();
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

        uint16_t common = -1;
        for (int world = 0; world < inputSize; world++) {
            common &= inputImages[world]->colors;
        }
        for (int world = 0; world < testSize; world++) {
            common &= testInput[world]->colors;
        }

        MostPopularColor<WORLDS, R> *mostPopularCol = memory.allocate<MostPopularColor<WORLDS, R> >();
        mostPopularCol->constColors = common;
        mostPopularCol->setData(input);
        mostPopularCol->recalcAll();
        addObject<Col>(colQueue, mostPopularCol);

        SecondPopularColor<WORLDS, R> *secondPopularCol = memory.allocate<SecondPopularColor<WORLDS, R> >();
        secondPopularCol->constColors = common;
        secondPopularCol->setData(input);
        secondPopularCol->recalcAll();
        addObject<Col>(colQueue, secondPopularCol);

        ThirdPopularColor<WORLDS, R> *thirdPopularCol = memory.allocate<ThirdPopularColor<WORLDS, R> >();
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
                ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                goal->setData(combiner, COLORS, COLORS, mostPopularCol);
                addMonoGoal(goal);
                for (col_t col = -1; col < COLORS; col++) {
                    ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                    goal->setData(combiner, col, COLORS, mostPopularCol);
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
                ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                goal->setData(combiner, COLORS + 1, COLORS + 1, secondPopularCol);
                addMonoGoal(goal);
                for (col_t col = -1; col < COLORS; col++) {
                    ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                    goal->setData(combiner, col, COLORS + 1, secondPopularCol);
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
                ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                goal->setData(combiner, COLORS + 2, COLORS + 2, thirdPopularCol);
                addMonoGoal(goal);
                for (col_t col = -1; col < COLORS; col++) {
                    ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                    goal->setData(combiner, col, COLORS + 2, thirdPopularCol);
                    addMonoGoal(goal);
                }
            }
        }

        int outputWidth = output->r[0].width;
        int outputHeight = output->r[0].height;
        bool sameAsInput = true;
        bool fixedSize = true;
        for (int world = 0; world < WORLDS; world++) {
            Image<R> *in = input->r + world;
            Image<R> *out = output->r + world;
            int width = out->width;
            int height = out->height;
            if (width != outputWidth && height != outputHeight) {
                fixedSize = false;
            }
            if (width != in->width || height != in->height) {
                sameAsInput = false;
            }
        }

        OverlayCombiner<WORLDS, R> *combiner2 = NULL;
        if (sameAsInput) {
            Source<WORLDS, Col> *col = addConstant<Col, col_t>(colQueue, 0);
            newObject2(empty, ConstImage, imageQueue, Image<R>, bounds, col);
            newObject(NotBackground, monoQueue, Mono<R>, empty);

            MemState state = memory.save();
            combiner2 = memory.allocate<OverlayCombiner<WORLDS, R> >();
            if (combiner2->setData(mostPopularCol, secondPopularCol, thirdPopularCol, input, output)) {
                set->addGoal(combiner2);

                if (isColorEverywhereDefined(mostPopularCol)) {
                    ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                    goal->setData(combiner2, COLORS, COLORS, mostPopularCol);
                    addMonoGoal(goal);
                    for (col_t col = -1; col < COLORS; col++) {
                        ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                        goal->setData(combiner2, col, COLORS, mostPopularCol);
                        addMonoGoal(goal);
                    }
                }
                if (isColorEverywhereDefined(secondPopularCol)) {
                    ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                    goal->setData(combiner2, COLORS + 1, COLORS + 1, secondPopularCol);
                    addMonoGoal(goal);
                    for (col_t col = -1; col < COLORS; col++) {
                        ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                        goal->setData(combiner2, col, COLORS + 1, secondPopularCol);
                        addMonoGoal(goal);
                    }
                }
                if (isColorEverywhereDefined(thirdPopularCol)) {
                    ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                    goal->setData(combiner2, COLORS + 2, COLORS + 2, thirdPopularCol);
                    addMonoGoal(goal);
                    for (col_t col = -1; col < COLORS; col++) {
                        ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                        goal->setData(combiner2, col, COLORS + 2, thirdPopularCol);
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
            Source<WORLDS, Rect> *source = memory.allocate<Source<WORLDS, Rect> >();
            source->setAllData(&rect);
            addObject<Rect>(rectQueue, source);
            Source<WORLDS, Col> *col = addConstant<Col, col_t>(colQueue, 0);
            newObject2(empty, ConstImage, imageQueue, Image<R>, source, col);
            newObject(NotBackground, monoQueue, Mono<R>, empty);
        } //TODO same diff, same div

        FindImage<WORLDS, R> *find = memory.allocate<FindImage<WORLDS, R> >();
        find->setData(input, output);
        if (find->isReasonable()) {
            find->recalcAll();

            bool found = true;
            for (int world = 0; world < WORLDS; world++) {
                if (!find->r[world].size) {
                    found = false;
                    break;
                }
            }
            if (found) {
                cout << "attempt CropCombiner" << endl;
                CropCombiner<WORLDS, R> *combiner3 = memory.allocate<CropCombiner<WORLDS, R> >();
                combiner3->setDataAndAddGoals(input, output, find, *set);
            }
        }

        uint16_t colors = getUsedColors();
        for (col_t c = 0; c < COLORS; c++) {
            if (colors & 1) {
                Source<WORLDS, Col> *col = addConstant<Col, col_t>(colQueue, c);
                newObject(ConstImage, imageQueue, Image<R>, bounds, col);
                newObject2(colorChannel, ColorChannel, monoQueue, Mono<R>, input, col);
                newObject(TrimBlack, monoQueue, Mono<R>, colorChannel);
                newObject(BoundsWhite, rectQueue, Rect, colorChannel);

                ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                goal->setData(combiner, c, c, col);
                addMonoGoal(goal);

                if (combiner2) {
                    ColorChannelGoal<WORLDS, R>* goal2 = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                    goal2->setData(combiner2, c, c, col);
                    addMonoGoal(goal2);
                }
                for (col_t col2 = -1; col2 < COLORS; col2++) {
                    if (col2 != c) {
                        ColorChannelGoal<WORLDS, R>* goal = memory.allocate<ColorChannelGoal<WORLDS, R> >();
                        goal->setData(combiner, col2, c, col);
                        addMonoGoal(goal);

                        if (combiner2) {
                            ColorChannelGoal<WORLDS, R>* goal2 = memory.allocate<ColorChannelGoal<WORLDS, R> >();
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

        addObject(monoQueue, memory.allocate<Square3x3<WORLDS, R> >());
        addObject(monoQueue, memory.allocate<EmptySquare3x3<WORLDS, R> >());
        addObject(monoQueue, memory.allocate<Diamond3x3<WORLDS, R> >());
        addObject(monoQueue, memory.allocate<Cross3x3<WORLDS, R> >());
        addObject(monoQueue, memory.allocate<Skew3x3<WORLDS, R> >());
        addObject(monoQueue, memory.allocate<Corners3x3<WORLDS, R> >());
        addObject(monoQueue, memory.allocate<Horizontal3x3<WORLDS, R> >());
        addObject(monoQueue, memory.allocate<Vertical3x3<WORLDS, R> >());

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
            forEach(Mono<R>, mono, monoQueue) {
                bool img12_new = img1_new || mono_new;
                if (img12_new) {
                    //newObjectSol(OverlayOriginalColor, imageQueue, Image<R>, img1, mono);
                    newObjectSol(FractalImageMono, imageQueue, Image<R>, img1, mono);
                }
                /*too many forEach(Col, col, colQueue) {
                    if (img12_new || col_new) {
                        newObjectSol(OverlayMono, imageQueue, Image<R>, img1, mono, col);
                    }
                }*/
            }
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
            forEach(Pos, pos, posQueue) {
                if (img1_new || pos_new) {
                    newObject(GetColorAt, colQueue, Col, img1, pos);
                }
            }
        }
        forEach(Mono<R>, mono, monoQueue) {
            if (mono_new) {
                //newObjectSol(MonoToImageOriginalColor, imageQueue, Image<R>, mono);
                newObject(OriginalColor, colQueue, Col, mono);//T
                newObject(BoundsWhite, rectQueue, Rect, mono);//T
                newObject(BoundsMono, rectQueue, Rect, mono);
                newObject(CountWhite, numQueue, Num, mono);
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
                newObject(MoveDownEnlarge, monoQueue, Mono<R>, mono);
                newObject(MoveRightEnlarge, monoQueue, Mono<R>, mono);
                newObject(LineDown, monoQueue, Mono<R>, mono);
                newObject(LineRightDown, monoQueue, Mono<R>, mono);
                newObject(IsolatedHV, monoQueue, Mono<R>, mono);
                newObject(Isolated, monoQueue, Mono<R>, mono);
                newObject(BaloonsUp, monoQueue, Mono<R>, mono);
                newObject(FindSquare3x3, monoQueue, Mono<R>, mono);
                newObject(FindEmptySquare3x3, monoQueue, Mono<R>, mono);
                newObject(FindDiamond3x3, monoQueue, Mono<R>, mono);
                newObject(FindCross3x3, monoQueue, Mono<R>, mono);
                newObject(FindSkew3x3, monoQueue, Mono<R>, mono);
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
            if (pos_new) {
                newObject(PosX, numQueue, Num, pos);
                newObject(PosY, numQueue, Num, pos);
            }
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
                newObject(RectX1, numQueue, Num, rect);
                newObject(RectY1, numQueue, Num, rect);
                newObject(RectX2, numQueue, Num, rect);
                newObject(RectY2, numQueue, Num, rect);
                newObject(RectX2M1, numQueue, Num, rect);
                newObject(RectY2M1, numQueue, Num, rect);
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
                    newObject(Plus, numQueue, Num, num1, num2);
                    newObject(Divide, numQueue, Num, num1, num2);
                    newObject(Multiply, numQueue, Num, num1, num2);
                    newObject(Reminder, numQueue, Num, num1, num2);
                    newObject(Min, numQueue, Num, num1, num2);
                    newObject(Max, numQueue, Num, num1, num2);
                    newObject(Divisible, boolQueue, Bool, num1, num2);
                    newObject(Greater, boolQueue, Bool, num1, num2);
                    newObject(Smaller, boolQueue, Bool, num1, num2);
                    newObject(SmallerOrEquals, boolQueue, Bool, num1, num2);
                    newObject(GreaterOrEquals, boolQueue, Bool, num1, num2);
                    newObject(Equals, boolQueue, Bool, num1, num2);
                    newObject(NotEquals, boolQueue, Bool, num1, num2);
                }
            }
        }
        forEach(Col, col1, colQueue) {
            forEach(Col, col2, colQueue) {
                if (col1_new || col2_new) {
                    newObject(EqualsCol, boolQueue, Bool, col1, col2);
                    newObject(NotEqualsCol, boolQueue, Bool, col1, col2);
                }
            }
        }
        forEach(Bool, bool1, boolQueue) {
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
            forEach(Mono<R>, mono1, monoQueue) {
                forEach(Mono<R>, mono2, monoQueue) {
                    if (bool1_new || mono1_new || mono2_new) {
                        newObject(IfElseMono, monoQueue, Mono<R>, bool1, mono1, mono2);
                    }
                }
            }
            forEach(Image<R>, image1, imageQueue) {
                forEach(Image<R>, image2, imageQueue) {
                    if (image1_new || image1_new || image2_new) {
                        newObject(IfElseImage, imageQueue, Image<R>, bool1, image1, image2);
                    }
                }
            }
        }
        forEach(RectList, rectList, rectListQueue) {
            if (rectList_new) {
                newObject(RectListSize, numQueue, Num, rectList);
                newObject(PickLargestRect, rectQueue, Rect, rectList);
                newObject(PickLeftRect, rectQueue, Rect, rectList);
                newObject(PickRightRect, rectQueue, Rect, rectList);
                newObject(PickTopRect, rectQueue, Rect, rectList);
                newObject(PickBottomRect, rectQueue, Rect, rectList);
                newObject(PickSmallestRect, rectQueue, Rect, rectList);
                newObject(KeepSquaresRect, rectListQueue, RectList, rectList);
                newObject(KeepNotPointsRect, rectListQueue, RectList, rectList);
                newObject(KeepHorizontalLinesRect, rectListQueue, RectList, rectList);
                newObject(KeepVerticalLinesRect, rectListQueue, RectList, rectList);
                newObject(InflateRects, rectListQueue, RectList, rectList);
                //not implemented newObject(FillRects, monoQueue, Mono<R>, rectList);
                //not implemented newObject(OutlineRects, monoQueue, Mono<R>, rectList);
                //not implemented newObject(MarkCornersOfRects, monoQueue, Mono<R>, rectList);
            }
        }

        printQueues();
    }

    virtual bool solve(int64_t maxTime = CLOCKS_PER_SEC * (int64_t)20) {
        try {
            end = clock() + maxTime;
            cout << "max time = " << double(maxTime) / CLOCKS_PER_SEC << " " << end << endl;

            boolQueue = memory.allocate<Queue<TransformTempl<WORLDS, Bool> > >();
            numQueue = memory.allocate<Queue<TransformTempl<WORLDS, Num> > >();
            colQueue = memory.allocate<Queue<TransformTempl<WORLDS, Col> > >();
            posQueue = memory.allocate<Queue<TransformTempl<WORLDS, Pos> > >();
            rectQueue = memory.allocate<Queue<TransformTempl<WORLDS, Rect> > >();
            monoQueue = memory.allocate<Queue<TransformTempl<WORLDS, Mono<R> > > >();
            imageQueue = memory.allocate<Queue<TransformTempl<WORLDS, Image<R> > > >();
            monoListQueue = memory.allocate<Queue<TransformTempl<WORLDS, MonoList<R> > > >();
            rectListQueue = memory.allocate<Queue<TransformTempl<WORLDS, RectList > > >();

            set = memory.allocate<HashSet>();
            addConstants();
            for (int g = 0; ; g++) {
                cout << "Generation " << g << endl;
                generate();
            }

            /*forEach(Image<R>, image, imageQueue) {
                cout << "start " << typeid(*image).name() << endl;
                for (int world = 0; world < WORLDS; world++) {
                    image->print(world);
                }
                cout << "hash " << image->hash() << endl;
            }
            forEach(Mono<R>, mono, monoQueue) {
                cout << "start " << typeid(*mono).name() << endl;
                for (int world = 0; world < WORLDS; world++) {
                    mono->print(world);
                }
                cout << "hash " << mono->hash() << endl;
            }*/

            return false;
        } catch(TransformTempl<WORLDS, Image<R> >*recipe) {
            foundSolution = memory.allocate<Image<R> >(testSize);
            for (int world = 0; world < testSize; world++) {
                //cout << "test input " << world << endl;
                input->setData(0, testInput[world]);
                //input->print(0);
                recipe->recalcWithAncestors(0);
                //recipe->printRecipe();
                foundSolution[world] = recipe->r[0];
            }

            this->bestOutputString = getOutputString();

            for (int world = WORLDS; world < inputSize; world++) {
                input->setData(0, inputImages[world]);
                recipe->recalcWithAncestors(0);
                bool match = recipe->r[0] == *outputImages[world];
                cout << "world " << world << (match ? " matches" : " doesn't match") << endl;
                if (!match) {
                    throw NeedFullPicture();
                }
            }

            cout << "FOUND SOLUTION" << endl;
            for (int world = 0; world < testSize; world++) {
                cout << "world " << world << endl;
                foundSolution[world].print();
            }
            recipe->printRecipe();
            this->wasSolved = true;
            return true;
        }
    }

    virtual bool confirmSolution() const {
        if (testOutput) {
            bool ok = true;
            //cout << "cs " << testSize << " " << foundSolution << " " << testOutput << endl;
            for (int world = 0; world < testSize; world++) {
                //cout << world << " " << testOutput[world] << endl;
                if (!(foundSolution[world] == *testOutput[world])) {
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
        cout << "Task input_size=" << WORLDS << " test_size=" << testSize << " pixel_size=" << sizeof(R) << endl;
        for (int i = 0; i < WORLDS; i++) {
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

    virtual std::string getOutputString() const {
        std::string res = "";
        for (int i = 0; i < testSize; i++) {
            res += id + "_";
            res += (char)('0' + i);
            res += ",|";
            if (foundSolution) {
                const Image<R>& img = foundSolution[i];
                if (img.height > 0) {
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
                } else {
                    res += "0|";
                }
            } else {
                res += "0|";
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
        default:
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

Task* solve(std::string id, std::string jsonStr, int64_t maxTime, bool knownData) {
    cout << id << endl;
    Task * task = readTask(id, jsonStr, 2, true);
    #ifdef SKIP_IDLE_PASS
    if (!knownData) {
    #endif
        try {
            try {
                task->solve(maxTime);
            } catch(NeedFullPicture ex) {
                cout << "Some outputs doesn't match, trying again for all inputs" << endl;
                const std::string bestOutputString = task->bestOutputString;
                delete task;
                memory.print();
                memory.clear();

                task = readTask(id, jsonStr, 7, true);
                task->bestOutputString = bestOutputString;
                task->solve(maxTime * 3L);
            }
        } catch(char const *ex) {
            cerr << ex << endl;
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
        if (task->wasSolved) {
            solved++;
            if (task->confirmSolution()) {
                confirmed++;
                cout << "CONFIRMED" << endl;
            }
        }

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
        Task* task = solve(id, jsonStr, 360 * CLOCKS_PER_SEC, false);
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
        testTask("training", "0dfd9992");
        testTask("training", "29ec7d0e");
        testTask("training", "3631a71a");
        testTask("training", "484b58aa");
        testTask("training", "c3f564a4");
        testTask("training", "dc0a314f"); // more complicated
        testTask("training", "e26a3af2");
        testTask("training", "ff805c23");
        testTask("evaluation", "0934a4d8");
        testTask("evaluation", "903d1b4a");
        testTask("evaluation", "929ab4e9");
        testTask("evaluation", "c663677b");
        testTask("evaluation", "ca8f78db");
        testTask("evaluation", "de493100");
        testTask("evaluation", "e66aafb8");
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
        //testTask("evaluation", "22a4bbc2"); // no generation
        //testTask("evaluation", "25094a63"); // no generation
        //testTask("evaluation", "2546ccf6"); // no generation
        //testTask("evaluation", "73ccf9c2"); //world 2 matches but the result not
        //testTask("training", "1f85a75f"); //not cleaning lists
        testTask("training", "ba26e723"); //infinite loop?
        //solveDir("../ARC/data/training", 20);
        //solveDir("../ARC/data/evaluation", 20);
        //solveDir("/kaggle/input/abstraction-and-reasoning-challenge/test", 3600 * 9 - 1200);

        #ifdef RECIPE_STATS
            printRecipeStats();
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
//multithreading
//local reasoning
//try to send figures when no other idea
//carpet repair

