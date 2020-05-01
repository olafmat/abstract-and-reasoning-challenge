#include <vector>
#include <set>
#include <string>
#include <iostream>
#include <cstring>

using namespace std;

#define COLORS 10
#define MAX_SIZE 30

typedef int8_t col_t;
typedef int8_t num_t;

struct Value {
};

struct Bool: public Value {
	bool v;

	void print() const {
		cout << "Bool " << v << endl;
	}

	long hash() const {
		return 19825235956L + v;
	}

	bool verify() const {
	    return true;
	}

	operator bool() const {
		return v;
	}
};

struct Num: public Value {
	num_t v;

	void print() const {
		cout << "Num " << v << endl;
	}

	long hash() const {
		return 643346735582L + v;
	}

	bool verify() const {
	    return true;
	}

	operator num_t() const {
		return v;
	}
};

struct Col: public Value {
	col_t v;

	void print() const {
		cout << "Col " << v << endl;
	}

	long hash() const {
		return 1042401248902L + v;
	}

	bool verify() const {
	    return v >= -1 && v < COLORS;
	}

	operator col_t() const {
		return v;
	}
};

struct Pos: public Value {
	num_t x, y;

	void print() const {
		cout << "Pos " << x << "," << y << endl;
	}

	bool verify() const {
	    return true;
	}

	long hash() const {
		return 74392559835632L + (x << 8) + y;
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
	    return x2 >= x1 && y2 >= y1;
	}

	void print() const {
		cout << "Rect " << x1 << "," << y1 << " " << x2 << " " << y2 << endl;
	}

	long hash() const {
		return 6965941471509732L + x1 + (y1 << 8) + (x2 << 16) + (y2 << 24);
	}
};

Rect intersection(const Rect &a, const Rect &b) {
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

template<typename R> union BitwiseArray {
	R* r;
	uint64_t* ull;
};

template<typename R> union ConstBitwiseArray {
	const R* r;
	const uint64_t* ull;
};

template<typename R> R* andMask(R* res, const R* a, const R* b, int height) {
	BitwiseArray<R> bres;
	ConstBitwiseArray<R> ba, bb;
	bres.r = res;
	ba.r = a;
	bb.r = b;
	const int step = sizeof(uint64_t) / sizeof(R);

	int i;
	for(i = step; i <= height; i += step) {
		*bres.ull = *ba.ull & *bb.ull;
		bres.ull++;
		ba.ull++;
		bb.ull++;
	}
	for(i -= step; i < height; i++) {
		*bres.r = *ba.r & *bb.r;
		bres.r++;
		ba.r++;
		bb.r++;
	}

	return res;
};

template<typename R> R* orMask(R* res, const R* a, const R* b, int height) {
	BitwiseArray<R> bres;
	ConstBitwiseArray<R> ba, bb;
	bres.r = res;
	ba.r = a;
	bb.r = b;
	const int step = sizeof(uint64_t) / sizeof(R);

	int i;
	for(i = step; i <= height; i += step) {
		*bres.ull = *ba.ull | *bb.ull;
		bres.ull++;
		ba.ull++;
		bb.ull++;
	}
	for(i -= step; i < height; i++) {
		*bres.r = *ba.r | *bb.r;
		bres.r++;
		ba.r++;
		bb.r++;
	}

	return res;
};

template<typename R> R* notMask(R* res, const R* a, int width, int height) {
	const R mask = (R)((((uint64_t) 1) << width) - 1);
	for(int i = 0; i < height; i ++) {
		res[i] = a[i] ^ mask;
	}
	return res;
};

template<typename R> void resetInPlace(R* res, const R* b, int height) {
	if (!b) {
		return;
	}
	BitwiseArray<R> bres;
	ConstBitwiseArray<R> bb;
	bres.r = res;
	bb.r = b;
	const int step = sizeof(uint64_t) / sizeof(R);

	int i;
	for(i = step; i <= height; i += step) {
		*bres.ull &=~ *bb.ull;
		bres.ull++;
		bb.ull++;
	}
	for(i -= step; i < height; i++) {
		*bres.r &=~ *bb.r;
		bres.r++;
		bb.r++;
	}
};

template<typename R> R* overlayMask(R* res, const R* a, const R* background, const R* img, int height) {
	BitwiseArray<R> bres;
	ConstBitwiseArray<R> ba, bbackground, bimg;
	bres.r = res;
	ba.r = a;
	bbackground.r = background;
	bimg.r = img;
	const int step = sizeof(uint64_t) / sizeof(R);

	int i;
	for(i = step; i <= height; i += step) {
		*bres.ull = (*ba.ull & *bbackground.ull) | *bimg.ull;
		bres.ull++;
		ba.ull++;
		bbackground.ull++;
		bimg.ull++;
	}
	for(i -= step; i < height; i++) {
		*bres.r = (*ba.r & *bbackground.r) | *bimg.r;
		bres.r++;
		ba.r++;
		bbackground.r++;
		bimg.r++;
	}

	return res;
};

template<typename R> R* cloneMask(const R* src, int height) {
	if (!src) {
		return NULL;
	}
	R* res = new R[height];
	memcpy(res, src, height * sizeof(R));
	return res;	
};

template<typename R> const R* zeroMask() {
	static const R zeros[MAX_SIZE] = {0};
	return zeros;
};

template<typename R> R* nullifyIfEmpty(R* map, int height) {
	static const R zeros[MAX_SIZE] = {0};
	if (memcmp(map, zeros, height * sizeof(R)) == 0) {
	    delete map;
		return NULL;	
	}
	return map;
};

template<typename R> R inline rangeMask(int x1, int x2) {
	return (R)((((uint64_t) 1) << x2) - (((uint64_t) 1) << x1));
};

template<typename R> R* copyRect(const R* a, const R* b, const Rect where, int height) {
	if (a == NULL) {
		if (b == NULL) {
			return NULL;
		}
		a = zeroMask<R>();
	}
	if (b == NULL) {
		b = zeroMask<R>();
	}

	R* res = new R[height];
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
	return res;
};

template<typename R> void localFilter(R* res, const R* a, int width, int height, R (* kernel)(R prev, R cur, R next)) {
	const R mask = (R)((((uint64_t) 1) << width) - 1);
	R prev = 0;
	R next = a[0];
	int height1 = height - 1;
	for(int i = 0; i < height; i++) {
		R cur = next;
		next = i < height1 ? a[i + 1] : (R)0;
		res[i] = kernel(prev, cur, next) & mask;
		prev = cur;
	}
};

template<typename R> void localFilter2(R* res, const R* a, int width, int height, R (* kernel)(R prev, R cur, R next)) {
	R prev = 0;
	R next = a[0];
	int height1 = height - 1;
	for(int i = 0; i < height; i ++) {
		R cur = next;
		next = i < height1 ? a[i + 1] : (R)0;
		res[i] = kernel(prev, cur, next);
		prev = cur;
	}
};

template<typename R> struct Bitmap: public Value {
	num_t width;
	num_t height;

	Bitmap() {
	}

	Bitmap(num_t width, num_t height):
		width(width),
		height(height) {
	}

	inline Rect getRect() const {
		Rect r;
		r.x1 = 0;
		r.x2 = width;
		r.y1 = 0;
		r.y2 = height;
		return r;
	}

	inline R bitmask() const {
		return width < 64 ? (R)((((uint64_t) 1) << width) - 1) : ((R)0) - 1;
	}

	long hashR(const R* bitmap) const {
		if (bitmap == NULL) {
			return 997;
		}
		long res = 339385;
		for (int i = 0; i < height; i++) {
			res = res * 144451 + bitmap[i];
		}
		return res;
	}

	void printBitmap(const R* bitmap) const {
		for (int y = 0; y < this->height; y++) {
			for (int x = 0; x < this->width; x++) {
				cout << (bitmap[y] & (1 << x) ? 'X' : '.');
			}
			if (this->width < (sizeof(R) << 3) && (bitmap[y] >> this->width) != 0) {
				cout << endl << "ERROR too broad " << (int)this->width << ' ' << bitmap[y] << ' ' << y << endl;
			}
			cout << endl;
		}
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

	Mono(R r0, R r1, R r2):
		Bitmap<R>(3, 3),
		bitmap(new R[3]),
		color(0) {
		bitmap[0] = r0;
		bitmap[1] = r1;
		bitmap[2] = r2;
	}

	void prepareEmpty(num_t width, num_t height, col_t color) {
		if (bitmap) {
			//cout <<"del3" << endl;
			delete[] bitmap;
			bitmap = NULL;
		}
		this->width = width;
		this->height = height;
		this->color = color;
	}

	R* prepare(num_t width, num_t height, col_t color) {
		if (bitmap) {
			if (height != this->height) {
				//cout <<"del4" << endl;
				delete[] bitmap;
				bitmap = new R[height];
				this->height = height;
			}
		} else {
			bitmap = new R[height];
			this->height = height;
		}
		this->width = width;
		this->color = color;
		return bitmap;
	}

    void localFilter(const Mono<R>& a, R (* kernel)(R prev, R cur, R next)) {
        if (!a.bitmap || !a.height) {
            this->prepareEmpty(a.width, a.height, a.color);
        } else {
            R* res = this->prepare(a.width, a.height, a.color);
            ::localFilter<R>(res, a.bitmap, a.width, a.height, kernel);
        }
    }

    void localFilter2(const Mono<R>& a, R (* kernel)(R prev, R cur, R next)) {
        if (!a.bitmap || !a.height) {
            this->prepareEmpty(a.width, a.height, a.color);
        } else {
            R* res = this->prepare(a.width, a.height, a.color);
            ::localFilter2<R>(res, a.bitmap, a.width, a.height, kernel);
        }
    }

	void print() const {
		cout << "Mono " << (int)this->width << "x" << (int)this->height << " color " << (int)this->color << endl;
		this->printBitmap(this->bitmap);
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

	void deleteBitmap() {
		if (bitmap) {
			//cout <<"del1" << endl;
			delete[] bitmap;
		}
	}
};

template<typename R> struct Image: public Bitmap<R> {
	const R* bitmaps[COLORS];

	Image() {
		memset(bitmaps, 0, sizeof(bitmaps));
	}

	const R* getBackground() const {
		const R* background = bitmaps[0];
		if (background == NULL) {
			background = zeroMask<R>();
		}
		return background;
	}

	col_t guessColor() const {
		col_t col = 0;
		for (int c = 1; c < COLORS; c++) {
			if (!bitmaps[c]) {
				if (col) {
					return -1;
				}
				col = c;
			}
		}
		return col;
	}

	void deleteBitmaps() {
		for (int c = 0; c < COLORS; c++) {
			if (bitmaps[c]) {
				//cout <<"del2" << endl;
				delete[] bitmaps[c];
			}
		}
	}

	void prepare(num_t width, num_t height) {
		deleteBitmaps();
		this->width = width;
		this->height = height;
	}

	void createBackground() {
		R* background = new R[this->height];
		const R mask = this->bitmask();
		for (int y = 0; y < this->height; y++) {
			background[y] = mask;
		}
		for (int c = 1; c < COLORS; c++) {
			resetInPlace<R>(background, this->bitmaps[c], this->height);
		}
		this->bitmaps[0] = background;
	}

	void print() const {
		cout << "Image " << (int)this->width << "x" << (int)this->height << endl;
		for (num_t y = 0; y < this->height; y++) {
			for (num_t x = 0; x < this->width; x++) {
				int found = 0;
				for (int c = 0; c < COLORS; c++) {
					if (this->bitmaps[c] && 
						(this->bitmaps[c][y] & (1 << x))) {
						cout << (int)c;
						found++;
					}
				}
				if (found != 1) {
					cout << endl << "ERROR " << found << endl;
				}
			}
			cout << endl;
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
				for (int c = 0; c < COLORS; c++) {
					if (this->bitmaps[c] &&
						(this->bitmaps[c][y] & (((R)1) << x)) != ((R)0)) {
						found++;
					}
				}
				if (found != 1) {
    			    cout << "ver4 " << found << " " << (int)x << " " << (int)y << endl;
                    /*for (int c = 0; c < COLORS; c++) {
                        cout << c << (this->bitmaps[c] != NULL) <<
                            (this->bitmaps[c] &&
                            (this->bitmaps[c][y] & (((R)1) << x)) != ((R)0)) << endl;
                    }*/
                    printBitmaps();
				    return false;
				}
			}
		}
		for (int c = 0; c < COLORS; c++) {
            if (!this->verifyBitmap(this->bitmaps[c])) {
			    cout << "ver5 " << c << endl;
                return false;
            }
        }
		return true;
	}

	void printBitmaps() const {
		for (int c = 0; c < COLORS; c++) {
			cout << endl << "color " << (int)c << endl;
			if (!this->bitmaps[c]) {
				cout << "empty" << endl;
			} else {
				this->printBitmap(this->bitmaps[c]);
			}
		}
	}

	long hash() const {
		long res = 5892659853985L + (this->height << 16) + (this->width << 8);
		for (int c = 0; c < COLORS; c++) {			
			res = res * 997 + this->hashR(bitmaps[c]);
		}
		return res;
	}
};

template<typename R> struct TestData;

class Transform {
public:
	virtual void recalc()=0;

	virtual void recalcAll(std::set<Transform*> &calculated)=0;

	virtual void recalcAll() {
	    std::set<Transform*> *calculated = new std::set<Transform*>();
        recalcAll(*calculated);
        delete calculated;
	}

	virtual long hash() const=0;

	virtual void print() const=0;

	virtual ~Transform() {};
};

template <class V> class TransformTempl: public Transform {
public:
	V r;

	inline operator const V() const {
		return r;
	}

	virtual long hash() const {
		return r.hash();
	}

	virtual void print() const {
		r.print();
	}

	virtual ~TransformTempl() {};
};

template<class V> class Source: public TransformTempl<V> {
public:
	Source(const V& r) {
		this->r = r;
	}

	virtual void recalc() {
	} 

	virtual void recalcAll(std::set<Transform*> &calculated) {
		calculated.insert(this);
	}

	virtual ~Source() {};
};

template<class V, class S1> class Transform1: public TransformTempl<V> {
public:
	TransformTempl<S1> *s1;

	void setData(Transform *source) {
		this->s1 = (TransformTempl<S1>*)(source);
	}

	virtual void recalcAll(std::set<Transform*> &calculated) {
		if (!calculated.count(this)) {
			calculated.insert(this);
			s1->recalcAll(calculated);
			this->recalc();
		}
	}

	virtual ~Transform1() {};
};

template<class V, class S1, class S2> class Transform2: public TransformTempl<V> {
public:
	TransformTempl<S1> *s1;
	TransformTempl<S2> *s2;

	void setData(Transform *s1, Transform *s2) {
		this->s1 = (TransformTempl<S1>*)(s1);
		this->s2 = (TransformTempl<S2>*)(s2);
	}

	virtual void recalcAll(std::set<Transform*> &calculated) {
		if (!calculated.count(this)) {
			calculated.insert(this);
			s1->recalcAll(calculated);
			s2->recalcAll(calculated);
			this->recalc();
		}
	}

	virtual ~Transform2() {};
};

template<class V, class S1, class S2, class S3> class Transform3: public TransformTempl<V> {
public:
	TransformTempl<S1> *s1;
	TransformTempl<S2> *s2;
	TransformTempl<S3> *s3;

	void setData(Transform *s1, Transform *s2, Transform *s3) {
		this->s1 = (TransformTempl<S1>*)(s1);
		this->s2 = (TransformTempl<S2>*)(s2);
		this->s3 = (TransformTempl<S3>*)(s3);
	}

	virtual void recalcAll(std::set<Transform*> &calculated) {
		if (!calculated.count(this)) {
			calculated.insert(this);
			s1->recalcAll(calculated);
			s2->recalcAll(calculated);
			s3->recalcAll(calculated);
			this->recalc();
		}
	}

	virtual ~Transform3() {};
};

template<typename R> class OverlayImage: public Transform2<Image<R>, Image<R>, Image<R> > {
public:
	virtual void recalc() {
		const Image<R> c1 = *this->s1;
		const Image<R> c2 = *this->s2;
		this->r.prepare(c1.width, c1.height);
		const num_t height = c1.height;
		const R* background = c2.getBackground();
		for (int c = 1; c < COLORS; c++) {
			const R* m1 = c1.bitmaps[c];
			const R* m2 = c2.bitmaps[c];
			R* b;
			if (m1 == NULL) {
				if (m2 == NULL) {
					b = NULL;
				} else {
				    b = new R[height];
				    memcpy(b, m2, height * sizeof(R));
				}
			} else {
				if (m2 == NULL) {
				    b = new R[height];
					b = nullifyIfEmpty<R>(andMask<R>(b, m1, background, height), height);
				} else {
				    b = new R[height];
					b = nullifyIfEmpty<R>(overlayMask<R>(b, m1, background, m2, height), height);
				}
			}
			this->r.bitmaps[c] = b;
		}
		this->r.createBackground();
	} 

    static OverlayImage<R>* create(TestData<R> &data) {
        OverlayImage<R> *obj = new OverlayImage<R>();
        obj->setData(data.img1, data.img2);
        return obj;
    }

	virtual ~OverlayImage() {};
};

template<typename R> class CopyRectImage: public Transform3<Image<R>, Image<R>, Image<R>, Rect> {
public:
	virtual void recalc() {
		const Image<R> c1 = *this->s1;
		const Image<R> c2 = *this->s2;
		const Rect c3 = intersection(*this->s3, c2.getRect());
		this->r.prepare(c1.width, c1.height);
		for (int c = 0; c < COLORS; c++) {
			this->r.bitmaps[c] = copyRect<R>(c1.bitmaps[c], c2.bitmaps[c], c3, c1.height);
		}
	}

    static CopyRectImage* create(TestData<R> &data) {
        CopyRectImage *obj = new CopyRectImage();
        obj->setData(data.img1, data.img2, data.r1);
        return obj;
    }

	virtual ~CopyRectImage() {};
};

template<typename R> class ColorChannel: public Transform2<Mono<R>, Image<R>, Col> {
public:
	virtual void recalc() {
		const Image<R> c1 = *this->s1;
		const col_t c2 = (Col)*this->s2;
		const R* b = c1.bitmaps[c2];
		if (b == NULL) {
		    this->r.prepareEmpty(c1.width, c1.height, c2);
		} else {
    		this->r.prepare(c1.width, c1.height, c2);
    		memcpy(this->r.bitmap, b, c1.height * sizeof(R));
    	}
	}

    static ColorChannel<R>* create(TestData<R> &data) {
        ColorChannel<R> *obj = new ColorChannel<R>();
        obj->setData(data.img1, data.c1);
        return obj;
    }

	virtual ~ColorChannel() {};
};

template<typename R> class ReplaceColor: public Transform3<Image<R>, Image<R>, Col, Col> {
public:
	virtual void recalc() {
		const Image<R> c1 = *this->s1;
		const col_t c2 = (Col)*this->s2;
		const col_t c3 = (Col)*this->s3;
		this->r.prepare(c1.width, c1.height);
		for (int c = 0; c < COLORS; c++) {
			if (c == c3 && c1.bitmaps[c2] != NULL) {
			    if (c1.bitmaps[c3] != NULL) {
			        R* b = new R[c1.height];
				    orMask<R>(b, c1.bitmaps[c2], c1.bitmaps[c3], c1.height);
				    this->r.bitmaps[c] = b;
			    } else {
                	this->r.bitmaps[c] = cloneMask<R>(c1.bitmaps[c2], c1.height);
                }
			} else if (c == c2) {
                this->r.bitmaps[c] = NULL;
            } else {
				this->r.bitmaps[c] = cloneMask<R>(c1.bitmaps[c], c1.height);
			}
		}
	}

    static ReplaceColor<R>* create(TestData<R> &data) {
        ReplaceColor<R> *obj = new ReplaceColor<R>();
        obj->setData(data.img1, data.c1, data.c2);
        return obj;
    }

	virtual ~ReplaceColor() {};
};

template<typename R> class NotBackground: public Transform1<Mono<R>, Image<R> > {
public:
	virtual void recalc() {
		const Image<R> c1 = *this->s1;
		R* res = this->r.prepare(c1.width, c1.height, c1.guessColor());
		const R* background = c1.bitmaps[0];
    	notMask<R>(res, background ? background : zeroMask<R>(), c1.width, c1.height);
	}

    static NotBackground<R>* create(TestData<R> &data) {
        NotBackground<R> *obj = new NotBackground<R>();
        obj->setData(data.img1);
        return obj;
    }

	virtual ~NotBackground() {};
};

template<typename R> class Square3x3: public Source<Mono<R> > {
public:
	Square3x3(): Source<Mono<R> >(Mono<R>(7, 7, 7)) {
	}

	virtual ~Square3x3() {};
};

template<typename R> class EmptySquare3x3: public Source<Mono<R> > {
public:
	EmptySquare3x3(): Source<Mono<R> >(Mono<R>(7, 5, 7)) {
	}

	virtual ~EmptySquare3x3() {};
};

template<typename R> class Diamond3x3: public Source<Mono<R> > {
public:
	Diamond3x3(): Source<Mono<R> >(Mono<R>(2, 5, 2)) {
	}

	virtual ~Diamond3x3() {};
};

template<typename R> class Cross3x3: public Source<Mono<R> > {
public:
	Cross3x3(): Source<Mono<R> >(Mono<R>(2, 7, 2)) {
	}

	virtual ~Cross3x3() {};
};

template<typename R> class Skew3x3: public Source<Mono<R> > {
public:
	Skew3x3(): Source<Mono<R> >(Mono<R>(5, 2, 5)) {
	}

	virtual ~Skew3x3() {};
};

template<typename R> class Corners3x3: public Source<Mono<R> > {
public:
	Corners3x3(): Source<Mono<R> >(Mono<R>(5, 0, 5)) {
	}

	virtual ~Corners3x3() {};
};

template<typename R> class Horizontal3x3: public Source<Mono<R> > {
public:
	Horizontal3x3(): Source<Mono<R> >(Mono<R>(0, 7, 0)) {
	}

	virtual ~Horizontal3x3() {};
};

template<typename R> class Vertical3x3: public Source<Mono<R> > {
public:
	Vertical3x3(): Source<Mono<R> >(Mono<R>(2, 2, 2)) {
	}

	virtual ~Vertical3x3() {};
};

template<typename R> class Negative: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
		    this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
    	   	R* res = this->r.prepare(c1.width, c1.height, c1.color);
		    notMask<R>(res, c1.bitmap, c1.width, c1.height);
		}
	}

    static Negative<R>* create(TestData<R> &data) {
        Negative<R> *obj = new Negative<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~Negative() {};
};

template<typename R> class Dilation: public Transform1<Mono<R>, Mono<R> > {
	static R kernel(R prev, R cur, R next) {
		return (prev | (cur << 1) | (cur >> 1) | next) &~ cur;
	}

public:
	virtual void recalc() {
		this->r.localFilter(*this->s1, kernel);
	}

    static Dilation<R>* create(TestData<R> &data) {
        Dilation<R> *obj = new Dilation<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~Dilation() {};
};

template<typename R> class Dilation2: public Transform1<Mono<R>, Mono<R> > {
	static R kernel(R prev, R cur, R next) {
		register R v = prev | cur | next;
		return ((v << 1) | v | (v >> 1)) &~ cur;
	}

public:
	virtual void recalc() {
		this->r.localFilter(*this->s1, kernel);
	}

    static Dilation2<R>* create(TestData<R> &data) {
        Dilation2<R> *obj = new Dilation2<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~Dilation2() {};
};

template<typename R> class Erosion: public Transform1<Mono<R>, Mono<R> > {
	static R kernel(R prev, R cur, R next) {
		return prev & (cur >> 1) & (cur << 1) & next;
	}

public:
	virtual void recalc() {
		this->r.localFilter2(*this->s1, kernel);
	}

    static Erosion<R>* create(TestData<R> &data) {
        Erosion<R> *obj = new Erosion<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~Erosion() {};
};


//From: https://www.geeksforgeeks.org/reverse-bits-using-lookup-table-in-o1-time/
#define R2(n)     n,     n + 2*64,     n + 1*64,     n + 3*64 
#define R4(n) R2(n), R2(n + 2*16), R2(n + 1*16), R2(n + 3*16) 
#define R6(n) R4(n), R4(n + 2*4 ), R4(n + 1*4 ), R4(n + 3*4 ) 
template<typename R> R reverseBits(R x, int width) {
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

template<typename R> class HorizontalFlip: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			for (int y = 0; y < c1.height; y++) {
				res[y] = reverseBits<R>(c1.bitmap[y], c1.width);
			}
		}
	}

    static HorizontalFlip<R>* create(TestData<R> &data) {
        HorizontalFlip<R> *obj = new HorizontalFlip<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~HorizontalFlip() {};
};

template<typename R> class VerticalFlip: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			int height1 = c1.height - 1;
			for (int y = 0; y <= height1; y++) {
				res[y] = c1.bitmap[height1 - y];
			}
		}
	}

    static VerticalFlip<R>* create(TestData<R> &data) {
        VerticalFlip<R> *obj = new VerticalFlip<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~VerticalFlip() {};
};

template<typename R> class RotateLeft: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.height, c1.width, c1.color);
		} else {
			R *res = this->r.prepare(c1.height, c1.width, c1.color);
			memset(res, 0, c1.width * sizeof(R));
			R mask = ((R) 1) << (c1.width - 1);
			R mask2 = ((R) 1) << (c1.height - 1);
			for (int y = 0; y < c1.height; y++) {
				R w = c1.bitmap[y];
				for (int x = 0; x < c1.width; x++) {
					res[x] >>= 1;
					if (w & mask) {
						res[x] += mask2;
					}
					w <<= 1;
				}
			}
		}
	}

    static RotateLeft<R>* create(TestData<R> &data) {
        RotateLeft<R> *obj = new RotateLeft<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~RotateLeft() {};
};

template<typename R> class RotateRight: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.height, c1.width, c1.color);
		} else {
			R *res = this->r.prepare(c1.height, c1.width, c1.color);
			memset(res, 0, c1.width * sizeof(R));
			for (int y = 0; y < c1.height; y++) {
				R w = c1.bitmap[y];
				for (int x = 0; x < c1.width; x++) {
					res[x] = (res[x] << 1) | (w & 1);
					w >>= 1;
				}
			}
		}
	}

    static RotateRight<R>* create(TestData<R> &data) {
        RotateRight<R> *obj = new RotateRight<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~RotateRight() {};
};

template<typename R> class Rotate180: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			int height1 = c1.height - 1;
			for (int y = 0; y <= height1; y++) {
				res[y] = reverseBits<R>(c1.bitmap[height1 - y], c1.width);
			}
		}
	}

    static Rotate180<R>* create(TestData<R> &data) {
        Rotate180<R> *obj = new Rotate180<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~Rotate180() {};
};

template<typename R> class CycleDown: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			res[0] = c1.bitmap[c1.height - 1];
			memcpy(res + 1, c1.bitmap, (c1.height - 1) * sizeof(R));
		}
	}

    static CycleDown<R>* create(TestData<R> &data) {
        CycleDown<R> *obj = new CycleDown<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~CycleDown() {};
};

template<typename R> class CycleUp: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			res[c1.height - 1] = c1.bitmap[0];
			memcpy(res, c1.bitmap + 1, (c1.height - 1) * sizeof(R));
		}
	}

    static CycleUp<R>* create(TestData<R> &data) {
        CycleUp<R> *obj = new CycleUp<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~CycleUp() {};
};

template<typename R> class CycleLeft: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			int width1 = c1.width - 1;
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			for (int y = 0; y < c1.height; y++) {
				R val = c1.bitmap[y];
				res[y] = (val >> 1) | ((val & 1) << width1);
			}
		}
	}

    static CycleLeft<R>* create(TestData<R> &data) {
        CycleLeft<R> *obj = new CycleLeft<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~CycleLeft() {};
};

template<typename R> class CycleRight: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			int width1 = c1.width - 1;
			R mask = (R)((((uint64_t)1) << c1.width) - 1);
			for (int y = 0; y < c1.height; y++) {
				R val = c1.bitmap[y];
				res[y] = ((val << 1) & mask) | (val >> width1);
			}
		}
	}

    static CycleRight<R>* create(TestData<R> &data) {
        CycleRight<R> *obj = new CycleRight<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~CycleRight() {};
};

template<typename R> class MoveDown: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			res[0] = 0;
			memcpy(res + 1, c1.bitmap, (c1.height - 1) * sizeof(R));
		}
	}

    static MoveDown<R>* create(TestData<R> &data) {
        MoveDown<R> *obj = new MoveDown<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~MoveDown() {};
};

template<typename R> class MoveUp: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			res[c1.height - 1] = 0;
			memcpy(res, c1.bitmap + 1, (c1.height - 1) * sizeof(R));
		}
	}

    static MoveUp<R>* create(TestData<R> &data) {
        MoveUp<R> *obj = new MoveUp<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~MoveUp() {};
};

template<typename R> class MoveLeft: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			for (int y = 0; y < c1.height; y++) {
				res[y] = (c1.bitmap[y] >> 1);
			}
		}
	}

    static MoveLeft<R>* create(TestData<R> &data) {
        MoveLeft<R> *obj = new MoveLeft<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~MoveLeft() {};
};

template<typename R> class MoveRight: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			R mask = (R)((((uint64_t)1) << c1.width) - 1);
			for (int y = 0; y < c1.height; y++) {
				res[y] = (c1.bitmap[y] << 1) & mask;
			}
		}
	}

    static MoveRight<R>* create(TestData<R> &data) {
        MoveRight<R> *obj = new MoveRight<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~MoveRight() {};
};

template<typename R> class MoveDownEnlarge: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height + 1, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height + 1, c1.color);
			res[0] = 0;
			memcpy(res + 1, c1.bitmap, c1.height * sizeof(R));
		}
	}

    static MoveDownEnlarge<R>* create(TestData<R> &data) {
        MoveDownEnlarge<R> *obj = new MoveDownEnlarge<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~MoveDownEnlarge() {};
};

template<typename R> class MoveRightEnlarge: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width + 1, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width + 1, c1.height, c1.color);
			for (int y = 0; y < c1.height; y++) {
				res[y] = (c1.bitmap[y] << 1);
			}
		}
	}

    static MoveRightEnlarge<R>* create(TestData<R> &data) {
        MoveRightEnlarge<R> *obj = new MoveRightEnlarge<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~MoveRightEnlarge() {};
};

template<typename R> class LineDown: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			R cur = 0;
			for (int y = 0; y < c1.height; y++) {
				res[y] = cur |= c1.bitmap[y];
			}
		}
	}

    static LineDown<R>* create(TestData<R> &data) {
        LineDown<R> *obj = new LineDown<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~LineDown() {};
};

template<typename R> class LineRightDown: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			R cur = 0;
			const R mask = (R)((((uint64_t)1) << c1.width) - 1);
			for (int y = 0; y < c1.height; y++) {
				cur |= c1.bitmap[y];
				res[y] = cur;
				cur = ((cur << 1) & mask);
				
			}
		}
	}

    static LineRightDown<R>* create(TestData<R> &data) {
        LineRightDown<R> *obj = new LineRightDown<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~LineRightDown() {};
};

template<typename R> class IsolatedHV: public Transform1<Mono<R>, Mono<R> > {
	static R kernel(R prev, R cur, R next) {
		return cur & ~(prev | next | (cur >> 1) | (cur << 1)); 
	}

public:
	virtual void recalc() {
		this->r.localFilter2(*this->s1, kernel);
	}

    static IsolatedHV<R>* create(TestData<R> &data) {
        IsolatedHV<R> *obj = new IsolatedHV<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~IsolatedHV() {};
};

template<typename R> class Isolated: public Transform1<Mono<R>, Mono<R> > {
	static R kernel(R prev, R cur, R next) {
		const R vert = cur | prev | next;
		return cur & ~(prev | next | (vert >> 1) | (vert << 1)); 
	}

public:
	virtual void recalc() {
		this->r.localFilter2(*this->s1, kernel);
	}

    static Isolated<R>* create(TestData<R> &data) {
        Isolated<R> *obj = new Isolated<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~Isolated() {};
};

template<typename R> class BaloonsDown: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			uint8_t histogram[MAX_SIZE];
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			memset(histogram, 0, sizeof(histogram));
			for (int y = 0; y < c1.height; y++) {
				R cur = c1.bitmap[y];
				for (int x = 0; x < c1.width; x++) {
					if (cur & 1) {
						histogram[x]++;
					}
					cur >>= 1;
				}
			}
			for (int y = 0; y < c1.height; y++) {
				R cur = 0;
				for (int x = c1.width - 1; x >= 0; x--) {
					cur <<= 1;
					if (histogram[x] > y) {
						cur++;
					}
				}
				res[y] = cur;						
			}
		}
	}

    static BaloonsDown<R>* create(TestData<R> &data) {
        BaloonsDown<R> *obj = new BaloonsDown<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~BaloonsDown() {};
};

template<typename R> class FindSquare3x3: public Transform1<Mono<R>, Mono<R> > {
	static R kernel(R prev, R cur, R next) {
		const R vert = cur & prev & next;
		return vert & (vert >> 1) & (vert << 1); 
	}

public:
	virtual void recalc() {
		this->r.localFilter2(*this->s1, kernel);
	}

    static FindSquare3x3<R>* create(TestData<R> &data) {
        FindSquare3x3<R> *obj = new FindSquare3x3<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~FindSquare3x3() {};
};

template<typename R> class FindEmptySquare3x3: public Transform1<Mono<R>, Mono<R> > {
	static R kernel(R prev, R cur, R next) {
		const R vert = prev & cur & next;
		return prev & ~cur & next & (vert >> 1) & (vert << 1); 
	}

public:
	virtual void recalc() {
		this->r.localFilter2(*this->s1, kernel);
	}

    static FindEmptySquare3x3<R>* create(TestData<R> &data) {
        FindEmptySquare3x3<R> *obj = new FindEmptySquare3x3<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~FindEmptySquare3x3() {};
};

template<typename R> class FindDiamond3x3: public Transform1<Mono<R>, Mono<R> > {
	static R kernel(R prev, R cur, R next) {
		return prev & ~cur & next & (cur >> 1) & (cur << 1); 
	}

public:
	virtual void recalc() {
		this->r.localFilter2(*this->s1, kernel);
	}

    static FindDiamond3x3<R>* create(TestData<R> &data) {
        FindDiamond3x3<R> *obj = new FindDiamond3x3<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~FindDiamond3x3() {};
};

template<typename R> class FindCross3x3: public Transform1<Mono<R>, Mono<R> > {
	static R kernel(R prev, R cur, R next) {
		return prev & cur & next & (cur >> 1) & (cur << 1); 
	}

public:
	virtual void recalc() {
		this->r.localFilter2(*this->s1, kernel);
	}

    static FindCross3x3<R>* create(TestData<R> &data) {
        FindCross3x3<R> *obj = new FindCross3x3<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~FindCross3x3() {};
};

template<typename R> class FindSkew3x3: public Transform1<Mono<R>, Mono<R> > {
	static R kernel(R prev, R cur, R next) {
		const R vert = prev & ~cur & next;
		return ~prev & cur & ~next & (vert >> 1) & (vert << 1); 
	}

public:
	virtual void recalc() {
		this->r.localFilter2(*this->s1, kernel);
	}

    static FindSkew3x3<R>* create(TestData<R> &data) {
        FindSkew3x3<R> *obj = new FindSkew3x3<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~FindSkew3x3() {};
};

template<typename R> class CompleteSquare2x2: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		const Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(c1.width, c1.height, c1.color);
		} else {
			R *res = this->r.prepare(c1.width, c1.height, c1.color);
			R cur = c1.bitmap[0];
			R prev;
			res[0] = 0;
			for (int y = 1; y < c1.height; y++) {
				prev = cur;
				cur = c1.bitmap[y];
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

    static CompleteSquare2x2<R>* create(TestData<R> &data) {
        CompleteSquare2x2<R> *obj = new CompleteSquare2x2<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~CompleteSquare2x2() {};
};

template<typename R> class TrimBlack: public Transform1<Mono<R>, Mono<R> > {
public:
	virtual void recalc() {
		Mono<R> c1 = *this->s1;
		if (!c1.bitmap) {
			this->r.prepareEmpty(0, 0, c1.color);
		} else {
			int y = 0;
			int y1 = -1;
			int y2;
			for (; y < c1.height; y++) {
				if (c1.bitmap[y]) {
					y1 = y;
					break;
				}
			}
			if (y1 < 0) {
				this->r.prepareEmpty(0, 0, c1.color);
				return;
			}
			R o = 0;
			for (; y < c1.height; y++) {
				R cur = c1.bitmap[y];
				o |= cur;
				if (cur)
					y2 = y;
			}
			int x1, width;
			for (x1 = 0; !(o & 1); x1++) {
				o >>= 1;
			}
			for (width = 0; o; width++) {
				o >>= 1;
			}
			int height = y2 - y1 + 1;
			
			R* res = this->r.prepare(width, height, c1.color);
			if (x1) {
				for (y = 0; y < height; y++) {
					res[y] = c1.bitmap[y + y1] >> x1;
				}
			} else {
				memcpy(res, c1.bitmap + y1, height * sizeof(R));
			}
		}
	}

    static TrimBlack<R>* create(TestData<R> &data) {
        TrimBlack<R> *obj = new TrimBlack<R>();
        obj->setData(data.mono1);
        return obj;
    }

	virtual ~TrimBlack() {};
};

template<typename R> class ConstImage: public Transform2<Image<R>, Rect, Col> {
public:
	virtual void recalc() {
		const Rect c1 = *this->s1;
		col_t c2 = (Col)*this->s2;
		const int width = c1.width();
		const int height = c1.height();
		this->r.prepare(width, height);

		const R mask = (((uint64_t)1) << width) - 1;
		R* res = new R[height];
		for (int y = 0; y < height; y++) {
			res[y] = mask;
		}

	    memset(this->r.bitmaps, 0, sizeof(this->r.bitmaps));
        this->r.bitmaps[c2] = res;
	}

    static ConstImage<R>* create(TestData<R> &data) {
        ConstImage<R> *obj = new ConstImage<R>();
        obj->setData(data.r1, data.c1);
        return obj;
    }

	virtual ~ConstImage() {};
};





template<typename R> class ImageSource: public Source<Image<R> > {
public:
	ImageSource(Image<R> *img): Source<Image<R> >(*img) {
	}

	virtual ~ImageSource() {};
};

template<typename R> Image<R>* text2image(int width, int height, const std::string arr[]) {
	R* bitmaps[COLORS] = {NULL};
	for (int y = 0; y < height; y++) {
		std::string row = arr[y];
		for (int x = 0; x < width; x++) {
			const col_t c = row[x] - '0';
			if (bitmaps[c] == NULL) {
				bitmaps[c] = new R[height];
				memset(bitmaps[c], 0, height * sizeof(R));
			}
			bitmaps[c][y] |= (((R) 1) << x);
		}
	}

	Image<R> *img = new Image<R>();
	img->prepare(width, height);
	memcpy(img->bitmaps, bitmaps, sizeof(bitmaps));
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
		cout << "width " << width << endl;
		return new ImageSource<uint8_t> 
			(text2image<uint8_t> (width, height, arr));
	} else if (width <= 16) {
		return new ImageSource<test_t> 
			(text2image<test_t> (width, height, arr));
	} else if (width <= 32) {
		return new ImageSource<uint32_t> 
			(text2image<uint32_t> (width, height, arr));
	} else if (width <= 64) {
		return new ImageSource<uint64_t> 
			(text2image<uint64_t> (width, height, arr));
	} else {
		return NULL;
	}
}

Transform *left(Transform *src) {
	RotateLeft<test_t> *left = new RotateLeft<test_t>();
	left->setData(src);
	left->recalc();
	return left;
}

uint64_t rand15() {
    return rand() & 32767;
}

template<typename R> R* randomBitmap(int width, int height) {
    R* bitmap = new R[height];
    for (int y = 0; y < height; y++) {
        uint64_t r = (((((((rand15() << 15) | rand15()) << 15) | rand15()) << 15) | rand15()) << 15) | rand15();
        bitmap[y] = r % (((uint64_t)1) << width);
    }
    return bitmap;
}

template<typename R> Image<R>* randomImage(int width, int height) {
    int col1 = 1 + rand() % (COLORS - 1);
    int col2, col3;
    do {
        col2 = 1 + rand() % (COLORS - 1);
    } while(col2 != col1);
    do {
        col3 = 1 + rand() % (COLORS - 1);
    } while(col3 != col1);

	R* bitmaps[COLORS] = {NULL};
	bitmaps[col1] = randomBitmap<R>(width, height);
	bitmaps[col2] = randomBitmap<R>(width, height);
	bitmaps[col3] = randomBitmap<R>(width, height);

	Image<R> *img = new Image<R>();
	img->prepare(width, height);
	memcpy(img->bitmaps, bitmaps, sizeof(bitmaps));
    img->createBackground();

    if (!img->verify()) {
        cout << "error in random image" << endl;
        return NULL;
    }

	return img;
}

col_t randomColor() {
    return rand() % COLORS;
}

template<typename R> Mono<R>* randomMono(int width, int height) {
    Mono<R> * mono = new Mono<R>();
    col_t col = rand() % (COLORS + 1) - 1;
    if (rand() % 10 != 0) {
        mono->prepare(width, height, col);
        R* bitmap = randomBitmap<R>(width, height);
        memcpy(mono->bitmap, bitmap, height * sizeof(R));
        delete bitmap;
    } else {
        mono->prepareEmpty(width, height, col);
    }

    if (!mono->verify()) {
        cout << "error in random mono" << endl;
        return NULL;
    }
    return mono;
}

Rect randomRect(int width, int height) {
    Rect r;
    r.x1 = rand() % width;
    r.x2 = r.x1 + rand() % (width - r.x1);
    r.y1 = rand() % height;
    r.y2 = r.y1 + rand() % (height - r.y1);
    return r;
}

template<typename R> struct TestData {
    ImageSource<R>* img1;
    ImageSource<R>* img2;
    Source<Mono<R> >* mono1;
    Source<Mono<R> >* mono2;
    Source<Col>* c1;
    Source<Col>* c2;
    Source<Rect>* r1;
    Source<Rect>* r2;
};

template<class T, typename R>bool test(std::string descr, T* (*create)(TestData<R> &data), int width, int height) {
    cout << descr << endl;

    TestData<R> d;

    for (int i = 0; i < 10000; i++) {
        Image<R>* limg1 = randomImage<R>(width, height);
        d.img1 = new ImageSource<R>(limg1);
        Image<R>* limg2 = randomImage<R>(width, height);
        d.img2 = new ImageSource<R>(limg2);
        Mono<R>* lmono1 = randomMono<R>(width, height);
        d.mono1 = new Source<Mono<R> >(*lmono1);
        Mono<R>* lmono2 = randomMono<R>(width, height);
        d.mono2 = new Source<Mono<R> >(*lmono2);

        Col *lcol1 = new Col();
        lcol1->v = randomColor();
        d.c1 = new Source<Col>(*lcol1);
        Col *lcol2 = new Col();
        lcol2->v = randomColor();
        d.c2 = new Source<Col>(*lcol2);
        Rect lr1 = randomRect(width, height);
        d.r1 = new Source<Rect>(lr1);
        Rect lr2 = randomRect(width, height);
        d.r2 = new Source<Rect>(lr2);

        T* oper = create(d);
        oper->Transform::recalcAll();
        if (!oper->r.verify()) {
            cout << "ERROR";
            //oper->r.print();
            limg1->printBitmaps();
            //cout << "aaa";
            //limg2->printBitmaps();
            //lmono1->print();
            oper->r.print();
            return false;
        }

        limg1->deleteBitmaps();
        limg2->deleteBitmaps();
        lmono1->deleteBitmap();
        lmono2->deleteBitmap();
        delete limg1;
        delete limg2;
        delete lmono1;
        delete lmono2;

        delete d.img1;
        delete d.img2;
        delete d.mono1;
        delete d.mono2;
        delete d.c1;
        delete d.c2;
        delete d.r1;
        delete d.r2;
    }
    return true;
}

#define TEST(Oper) test<Oper<R>, R>(#Oper, Oper<R>::create, width, height);

template<typename R> void testAll(int width, int height) {
    cout << endl << endl << "Tests for " << width << "x" << height << " size " << (sizeof(R) << 3) << endl;
    TEST(OverlayImage)
    TEST(CopyRectImage)
    TEST(ColorChannel)
    TEST(ReplaceColor)
    TEST(NotBackground)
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
    TEST(LineDown)
    TEST(LineRightDown)
    TEST(IsolatedHV)
    TEST(Isolated)
    TEST(BaloonsDown)
    TEST(FindSquare3x3)
    TEST(FindEmptySquare3x3)
    TEST(FindDiamond3x3)
    TEST(FindCross3x3)
    TEST(FindSkew3x3)
    TEST(CompleteSquare2x2)
    TEST(TrimBlack)
    TEST(ConstImage)
	(new Square3x3<test_t>())->r.verify();
	(new EmptySquare3x3<test_t>())->r.verify();
	(new Diamond3x3<test_t>())->r.verify();
	(new Cross3x3<test_t>())->r.verify();
	(new Skew3x3<test_t>())->r.verify();
	(new Corners3x3<test_t>())->r.verify();
	(new Horizontal3x3<test_t>())->r.verify();
	(new Vertical3x3<test_t>())->r.verify();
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
	Transform * a = text2source(10, dataA);
	a->print();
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
	Transform * b = text2source(10, dataB);
	Col *col1 = new Col();
	col1->v = 4;
	Source<Col> * sc1 = new Source<Col>(*col1);
	Col *col2 = new Col();
	col2->v = 2;
	Source<Col> * sc2 = new Source<Col>(*col2);
	Rect *r = new Rect();
	r -> x1 = 2;
	r -> x2 = 5;
	r -> y1 = 3;
	r -> y2 = 8;
	Source<Rect> * sr = new Source<Rect>(*r);
	Rect *r2 = new Rect();
	r2 -> x1 = 1;
	r2 -> x2 = 10;
	r2 -> y1 = 6;
	r2 -> y2 = 15;
	Source<Rect> * sr2 = new Source<Rect>(*r2);

	b->print();

	ConstImage<test_t> *con = new ConstImage<test_t>();
	con->setData(sr2, sc1);
	con->recalc();
	con->print();
	CopyRectImage<test_t> *copy = new CopyRectImage<test_t>();
	copy->setData(a, con, sr); 
	copy->Transform::recalcAll();
	copy->print();

	OverlayImage<test_t> *over = new OverlayImage<test_t>();
	b->print();
	over->setData(a, b);
	for (int n = 0; n < 100000000; n++) {
		over->recalc();
	}
	over->print();
	over->r.printBitmaps();

    cout << "a1" << endl;
	ReplaceColor<test_t> *repl = new ReplaceColor<test_t>();
	repl->setData(a, sc1, sc2);
	for (int n = 0; n < 100000000; n++) {
		repl->recalc();
	}
    cout << "a2" << endl;
	repl->print();
	//repl->r.printBitmaps();


	//ColorChannel<test_t> * pick = new ColorChannel<test_t>();
	//pick->setData(a, sc1);
	NotBackground<test_t> * pick = new NotBackground<test_t>();
	pick->setData(a);
	IsolatedHV<test_t> * erosion = new IsolatedHV<test_t>();
	erosion->setData(pick);
	erosion->Transform::recalcAll();
	erosion->print();
	for (int n = 0; n < 100000000; n++) {
		erosion->recalc();
	}

	typedef TrimBlack<test_t> InTest;
	InTest * neg = new InTest();
	neg->setData(erosion);
	neg->Transform::recalcAll();
	for (int n = 0; n < 100000000; n++) {
		neg->recalc();
	}
	pick->print();
	neg->print();

	(new Square3x3<test_t>())->print();	
	(new EmptySquare3x3<test_t>())->print();	
	(new Diamond3x3<test_t>())->print();	
	(new Cross3x3<test_t>())->print();	
	(new Skew3x3<test_t>())->print();	
	(new Corners3x3<test_t>())->print();	
	(new Horizontal3x3<test_t>())->print();	
	(new Vertical3x3<test_t>())->print();
}

int main() {
    testAll<uint8_t>(5, 11);
    testAll<uint8_t>(6, 10);
    testAll<uint8_t>(8, 8);
    testAll<uint16_t>(10, 11);
    testAll<uint16_t>(11, 10);
    testAll<uint16_t>(16, 16);
    testAll<uint32_t>(25, 11);
    testAll<uint32_t>(11, 25);
    testAll<uint32_t>(32, 3);
    testAll<uint64_t>(40, 11);
    testAll<uint64_t>(11, 40);
    testAll<uint64_t>(64, 3);
	return 0;
}
