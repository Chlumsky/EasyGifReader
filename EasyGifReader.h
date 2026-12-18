
#ifndef EASY_GIF_READER_H
#define EASY_GIF_READER_H

#include <cstddef>

//\\//\\//\\//\\//\\//\\//\\//\\//\\//\\//\\//\\//\\//\\//\\//
//
//  EASY GIF READER v1.2 by Viktor Chlumsky (c) 2021 - 2026
//  -------------------------------------------------------
//
//  This is a single-header C++ library that aims to simplify reading an animated GIF file.
//  It is built on top of and depends on giflib.
//  Include it in one translation unit after #define EASY_GIF_READER_IMPLEMENTATION to compile it in.
//
//  MIT license
//  https://github.com/Chlumsky/EasyGifReader
//

class EasyGifReader {
    struct Internal;
    struct FrameBounds;

public:
    typedef unsigned char PixelComponent;

    enum class Error {
        UNKNOWN,
        INVALID_OPERATION,
        OPEN_FAILED,
        READ_FAILED,
        INVALID_FILENAME,
        NOT_A_GIF_FILE,
        INVALID_GIF_FILE,
        OUT_OF_MEMORY,
        CLOSE_FAILED,
        NOT_READABLE,
        IMAGE_DEFECT,
        UNEXPECTED_EOF
    };

    struct FrameDuration {
        int centiseconds;
        int milliseconds() const;
        double seconds() const;
        FrameDuration &operator+=(FrameDuration other);
        FrameDuration &operator-=(FrameDuration other);
        FrameDuration operator+(FrameDuration other) const;
        FrameDuration operator-(FrameDuration other) const;
        bool operator==(FrameDuration other) const;
        bool operator!=(FrameDuration other) const;
        bool operator<(FrameDuration other) const;
        bool operator>(FrameDuration other) const;
        bool operator<=(FrameDuration other) const;
        bool operator>=(FrameDuration other) const;
    };

    class Frame {
    public:
        Frame();
        Frame(const Frame &orig);
        Frame(Frame &&orig);
        ~Frame();
        Frame &operator=(const Frame &orig);
        Frame &operator=(Frame &&orig);
        const PixelComponent *pixels() const;
        int width() const;
        int height() const;
        FrameDuration duration() const;
        FrameDuration rawDuration() const;
    protected:
        const Internal *parentData;
        int index;
        int w, h;
        void nextFrame();
    private:
        PixelComponent *pixelBuffer;
        std::size_t pixelBufferSize;
        int disposal;
        int delay;
        PixelComponent *row(int y);
        PixelComponent *corner(const FrameBounds &bounds);
    };

    class FrameIterator : public Frame {
    public:
        enum Position {
            BEGIN,
            END,
            LOOP_END
        };
        explicit FrameIterator(const EasyGifReader *reader = nullptr, Position position = BEGIN);
        FrameIterator &operator++();
        void operator++(int);
        bool operator==(const FrameIterator &other) const;
        bool operator!=(const FrameIterator &other) const;
        const Frame &operator*() const;
        const Frame *operator->() const;
        void rewind();
    };

    static EasyGifReader openFile(const char *filename);
    static EasyGifReader openMemory(const void *buffer, std::size_t size);
    static EasyGifReader openCustom(std::size_t (*readFunction)(void *outData, std::size_t size, void *userPtr), void *userPtr);

    EasyGifReader();
    EasyGifReader(const EasyGifReader &) = delete;
    EasyGifReader(EasyGifReader &&orig);
    ~EasyGifReader();
    EasyGifReader &operator=(const EasyGifReader &) = delete;
    EasyGifReader &operator=(EasyGifReader &&orig);

    int width() const;
    int height() const;
    int frameCount() const;
    int repeatCount() const;
    bool repeatsInfinitely() const;
    FrameIterator begin() const;
    FrameIterator end() const;
    FrameIterator loopEnd() const;

private:
    Internal *data;

    explicit EasyGifReader(Internal *data);

};

#endif // EASY_GIF_READER_H

#if defined(EASY_GIF_READER_IMPLEMENTATION) && !defined(EASY_GIF_READER_IMPLEMENTED)
#define EASY_GIF_READER_IMPLEMENTED

#if defined(_WIN32) && !defined(EASY_GIF_READER_NO_UTF8_FILENAME_SUPPORT)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <io.h>
#include <fcntl.h>
#include <share.h>
#include <Windows.h>
#endif

#include <cstring>
#include <algorithm>
#include <gif_lib.h>

#if !defined(GIFLIB_MAJOR) || GIFLIB_MAJOR < 5 || (GIFLIB_MAJOR == 5 && GIFLIB_MINOR < 1)
#error EasyGifReader requires giflib 5.1 or newer
#endif

struct EasyGifReader::Internal {
    static const std::size_t pxSize = 4;

    struct MemorySource {
        const void *dataPtr;
        std::size_t remainingSize;
    };
    struct CustomSource {
        std::size_t (*readFunction)(void *outData, std::size_t size, void *userPtr);
        void *userPtr;
    };

    GifFileType *gif;
    union {
        MemorySource memory;
        CustomSource custom;
    };
    int loopCount;
    std::size_t pixelBufferSize;

#if defined(_WIN32) && !defined(EASY_GIF_READER_NO_UTF8_FILENAME_SUPPORT)
    static int openFileHandleUTF8Win(const char *utf8Filename, int oFlag, int pMode);
#endif
    static Error translateErrorCode(int error);
    static FrameBounds frameBounds(GifFileType *gif, int imageIndex);
    static PixelComponent *allocatePixelBuffer(std::size_t size);
    static void clearRows(PixelComponent *dst, int width, int height, std::size_t dstStride);
    static void copyRows(PixelComponent *dst, const PixelComponent *src, int width, int height, std::size_t dstStride, std::size_t srcStride);
    static int memoryRead(GifFileType *gif, GifByteType *outData, int size);
    static int customRead(GifFileType *gif, GifByteType *outData, int size);
    static bool readLoopExtension(int &loopCount, const ExtensionBlock *extensionBlocks, int extensionBlockCount);
    static GraphicsControlBlock readGCBExtension(const ExtensionBlock *extensionBlocks, int extensionBlockCount);
};

struct EasyGifReader::FrameBounds {
    int x0, y0, x1, y1;
    int width() const;
    int height() const;
};

#if defined(_WIN32) && !defined(EASY_GIF_READER_NO_UTF8_FILENAME_SUPPORT)
int EasyGifReader::Internal::openFileHandleUTF8Win(const char *utf8Filename, int oFlag, int pMode) {
    int utf8FilenameLen = (int) std::strlen(utf8Filename);
    int wideFilenameCapacity = utf8FilenameLen+1;
    LPWSTR wideFilename = nullptr;
    try {
        wideFilename = new WCHAR[wideFilenameCapacity];
    } catch (...) {
        throw EasyGifReader::Error::OUT_OF_MEMORY;
    }
    int wideFilenameLen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8Filename, utf8FilenameLen, wideFilename, wideFilenameCapacity);
    if (wideFilenameLen <= 0 || wideFilenameLen >= wideFilenameCapacity) {
        delete[] wideFilename;
        throw EasyGifReader::Error::INVALID_FILENAME;
    }
    wideFilename[wideFilenameLen] = (WCHAR) 0;
    int fd = -1;
    if (_wsopen_s(&fd, wideFilename, oFlag, _SH_DENYNO, pMode))
        fd = -1;
    delete[] wideFilename;
    if (fd == -1)
        throw EasyGifReader::Error::OPEN_FAILED;
    return fd;
}
#endif

EasyGifReader::Error EasyGifReader::Internal::translateErrorCode(int error) {
    switch (error) {
        case D_GIF_ERR_OPEN_FAILED:
            return Error::OPEN_FAILED;
        case D_GIF_ERR_READ_FAILED:
            return Error::READ_FAILED;
        case D_GIF_ERR_NOT_GIF_FILE:
            return Error::NOT_A_GIF_FILE;
        case D_GIF_ERR_NO_SCRN_DSCR:
        case D_GIF_ERR_NO_IMAG_DSCR:
        case D_GIF_ERR_NO_COLOR_MAP:
        case D_GIF_ERR_WRONG_RECORD:
        case D_GIF_ERR_DATA_TOO_BIG:
            return Error::INVALID_GIF_FILE;
        case D_GIF_ERR_NOT_ENOUGH_MEM:
            return Error::OUT_OF_MEMORY;
        case D_GIF_ERR_CLOSE_FAILED:
            return Error::CLOSE_FAILED;
        case D_GIF_ERR_NOT_READABLE:
            return Error::NOT_READABLE;
        case D_GIF_ERR_IMAGE_DEFECT:
            return Error::IMAGE_DEFECT;
        case D_GIF_ERR_EOF_TOO_SOON:
            return Error::UNEXPECTED_EOF;
        default:
            return Error::UNKNOWN;
    }
}

EasyGifReader::FrameBounds EasyGifReader::Internal::frameBounds(GifFileType *gif, int imageIndex) {
    const GifImageDesc &imageDesc = gif->SavedImages[imageIndex].ImageDesc;
    FrameBounds bounds;
    bounds.x0 = (std::min)((std::max)(imageDesc.Left, 0), gif->SWidth);
    bounds.y0 = (std::min)((std::max)(imageDesc.Top, 0), gif->SHeight);
    bounds.x1 = (std::max)((std::min)(imageDesc.Left+imageDesc.Width, gif->SWidth), bounds.x0);
    bounds.y1 = (std::max)((std::min)(imageDesc.Top+imageDesc.Height, gif->SHeight), bounds.y0);
    if (bounds.x0 == bounds.x1 || bounds.y0 == bounds.y1)
        bounds.x0 = bounds.y0 = bounds.x1 = bounds.y1 = 0;
    return bounds;
}

EasyGifReader::PixelComponent *EasyGifReader::Internal::allocatePixelBuffer(std::size_t size) {
    try {
        return new PixelComponent[size];
    } catch (...) {
        throw Error::OUT_OF_MEMORY;
    }
}

void EasyGifReader::Internal::clearRows(PixelComponent *dst, int width, int height, std::size_t dstStride) {
    for (int y = 0; y < height; ++y) {
        std::memset(dst, 0, pxSize*width);
        dst += dstStride;
    }
}

void EasyGifReader::Internal::copyRows(PixelComponent *dst, const PixelComponent *src, int width, int height, std::size_t dstStride, std::size_t srcStride) {
    for (int y = 0; y < height; ++y) {
        std::memcpy(dst, src, pxSize*width);
        dst += dstStride;
        src += srcStride;
    }
}

int EasyGifReader::FrameDuration::milliseconds() const {
    return 10*centiseconds;
}

double EasyGifReader::FrameDuration::seconds() const {
    return .01*centiseconds;
}

EasyGifReader::FrameDuration &EasyGifReader::FrameDuration::operator+=(FrameDuration other) {
    centiseconds += other.centiseconds;
    return *this;
}

EasyGifReader::FrameDuration &EasyGifReader::FrameDuration::operator-=(FrameDuration other) {
    centiseconds -= other.centiseconds;
    return *this;
}

EasyGifReader::FrameDuration EasyGifReader::FrameDuration::operator+(FrameDuration other) const {
    return FrameDuration { centiseconds+other.centiseconds };
}

EasyGifReader::FrameDuration EasyGifReader::FrameDuration::operator-(FrameDuration other) const {
    return FrameDuration { centiseconds-other.centiseconds };
}

bool EasyGifReader::FrameDuration::operator==(FrameDuration other) const {
    return centiseconds == other.centiseconds;
}

bool EasyGifReader::FrameDuration::operator!=(FrameDuration other) const {
    return centiseconds != other.centiseconds;
}

bool EasyGifReader::FrameDuration::operator<(FrameDuration other) const {
    return centiseconds < other.centiseconds;
}

bool EasyGifReader::FrameDuration::operator>(FrameDuration other) const {
    return centiseconds > other.centiseconds;
}

bool EasyGifReader::FrameDuration::operator<=(FrameDuration other) const {
    return centiseconds <= other.centiseconds;
}

bool EasyGifReader::FrameDuration::operator>=(FrameDuration other) const {
    return centiseconds >= other.centiseconds;
}

EasyGifReader::Frame::Frame() : parentData(nullptr), index(-1), w(0), h(0), pixelBuffer(nullptr), pixelBufferSize(0), disposal(DISPOSAL_UNSPECIFIED), delay(0) { }

EasyGifReader::Frame::Frame(const Frame &orig) : parentData(orig.parentData), index(orig.index), w(orig.w), h(orig.h), pixelBuffer(nullptr), pixelBufferSize(0), disposal(orig.disposal), delay(orig.delay) {
    if (orig.pixelBuffer) {
        pixelBuffer = Internal::allocatePixelBuffer(orig.pixelBufferSize);
        std::memcpy(pixelBuffer, orig.pixelBuffer, orig.pixelBufferSize);
        pixelBufferSize = orig.pixelBufferSize;
    }
}

EasyGifReader::Frame::Frame(Frame &&orig) : parentData(orig.parentData), index(orig.index), w(orig.w), h(orig.h), pixelBuffer(orig.pixelBuffer), pixelBufferSize(orig.pixelBufferSize), disposal(orig.disposal), delay(orig.delay) {
    orig.pixelBuffer = nullptr;
    orig.pixelBufferSize = 0;
}

EasyGifReader::Frame::~Frame() {
    delete[] pixelBuffer;
}

EasyGifReader::Frame &EasyGifReader::Frame::operator=(const Frame &orig) {
    if (this != &orig) {
        PixelComponent *newPixelBuffer = nullptr;
        if (orig.pixelBuffer) {
            newPixelBuffer = pixelBuffer && pixelBufferSize == orig.pixelBufferSize ? pixelBuffer : Internal::allocatePixelBuffer(orig.pixelBufferSize);
            std::memcpy(newPixelBuffer, orig.pixelBuffer, orig.pixelBufferSize);
        }
        if (pixelBuffer != newPixelBuffer)
            delete[] pixelBuffer;
        pixelBuffer = newPixelBuffer;
        pixelBufferSize = orig.pixelBufferSize;
        parentData = orig.parentData;
        index = orig.index;
        w = orig.w, h = orig.h;
        disposal = orig.disposal;
        delay = orig.delay;
    }
    return *this;
}

EasyGifReader::Frame &EasyGifReader::Frame::operator=(Frame &&orig) {
    if (this != &orig) {
        delete[] pixelBuffer;
        parentData = orig.parentData;
        index = orig.index;
        w = orig.w, h = orig.h;
        disposal = orig.disposal;
        delay = orig.delay;
        pixelBuffer = orig.pixelBuffer;
        pixelBufferSize = orig.pixelBufferSize;
        orig.pixelBuffer = nullptr;
        orig.pixelBufferSize = 0;
    }
    return *this;
}

const EasyGifReader::PixelComponent *EasyGifReader::Frame::pixels() const {
    return pixelBuffer;
}

int EasyGifReader::Frame::width() const {
    return w;
}

int EasyGifReader::Frame::height() const {
    return h;
}

EasyGifReader::FrameDuration EasyGifReader::Frame::duration() const {
    return FrameDuration { delay > 1 ? delay : 10 };
}

EasyGifReader::FrameDuration EasyGifReader::Frame::rawDuration() const {
    return FrameDuration { delay };
}

void EasyGifReader::Frame::nextFrame() {
    if (!(parentData && parentData->gif))
        throw Error::INVALID_OPERATION;
    ++index;
    if (!parentData->gif->ImageCount || (parentData->loopCount && index >= parentData->loopCount*parentData->gif->ImageCount))
        return;
    int imageIndex = index%parentData->gif->ImageCount;
    if (!pixelBuffer) {
        if (!imageIndex) {
            pixelBuffer = Internal::allocatePixelBuffer(parentData->pixelBufferSize);
            pixelBufferSize = parentData->pixelBufferSize;
        } else
            throw Error::INVALID_OPERATION;
    }
    GraphicsControlBlock gcb = Internal::readGCBExtension(parentData->gif->SavedImages[imageIndex].ExtensionBlocks, parentData->gif->SavedImages[imageIndex].ExtensionBlockCount);
    delay = gcb.DelayTime;
    const ColorMapObject *colorMap = parentData->gif->SavedImages[imageIndex].ImageDesc.ColorMap;
    if (!colorMap)
        colorMap = parentData->gif->SColorMap;
    const GifImageDesc &imageDesc = parentData->gif->SavedImages[imageIndex].ImageDesc;
    const GifByteType *raster = parentData->gif->SavedImages[imageIndex].RasterBits;
    if (!colorMap || (!raster && imageDesc.Width > 0 && imageDesc.Height > 0))
        throw Error::INVALID_GIF_FILE;
    FrameBounds frameBounds = Internal::frameBounds(parentData->gif, imageIndex);
    if (gcb.TransparentColor >= 0 || frameBounds.x0 > 0 || frameBounds.x1 < w || frameBounds.y0 > 0 || frameBounds.y1 < h || gcb.DisposalMode == DISPOSE_PREVIOUS) {
        if (!imageIndex)
            std::memset(pixelBuffer, 0, Internal::pxSize*w*h);
        else if (disposal == DISPOSE_BACKGROUND || disposal == DISPOSE_PREVIOUS) {
            FrameBounds prevBounds = Internal::frameBounds(parentData->gif, imageIndex-1);
            if (disposal == DISPOSE_PREVIOUS)
                Internal::copyRows(corner(prevBounds), pixelBuffer+Internal::pxSize*w*h, prevBounds.width(), prevBounds.height(), Internal::pxSize*w, Internal::pxSize*prevBounds.width());
            else
                Internal::clearRows(corner(prevBounds), prevBounds.width(), prevBounds.height(), Internal::pxSize*w);
        }
    }
    disposal = gcb.DisposalMode;
    if (disposal == DISPOSE_PREVIOUS) {
        if (imageIndex && imageIndex < parentData->gif->ImageCount-1)
            Internal::copyRows(pixelBuffer+Internal::pxSize*w*h, corner(frameBounds), frameBounds.width(), frameBounds.height(), Internal::pxSize*frameBounds.width(), Internal::pxSize*w);
        else
            disposal = DISPOSE_BACKGROUND;
    }
    for (int y = frameBounds.y0; y < frameBounds.y1; ++y) {
        PixelComponent *dst = row(y)+Internal::pxSize*frameBounds.x0;
        const GifByteType *src = raster+((std::size_t) imageDesc.Width*(y-imageDesc.Top)+(frameBounds.x0-imageDesc.Left));
        for (int x = frameBounds.x0; x < frameBounds.x1; ++x) {
            int i = int(*src++);
            if (i != gcb.TransparentColor) {
                if (i < colorMap->ColorCount) {
                    const GifColorType &c = colorMap->Colors[i];
                    dst[0] = c.Red;
                    dst[1] = c.Green;
                    dst[2] = c.Blue;
                } else // Index outside the color map is displayed as black by Chrome
                    dst[0] = dst[1] = dst[2] = PixelComponent(0);
                dst[3] = PixelComponent(0xff);
            }
            dst += Internal::pxSize;
        }
    }
}

EasyGifReader::PixelComponent *EasyGifReader::Frame::row(int y) {
#ifdef EASY_GIF_READER_BOTTOM_TO_TOP_ROWS
    return pixelBuffer+Internal::pxSize*w*(h-y-1);
#else
    return pixelBuffer+Internal::pxSize*w*y;
#endif
}

EasyGifReader::PixelComponent *EasyGifReader::Frame::corner(const FrameBounds &bounds) {
#ifdef EASY_GIF_READER_BOTTOM_TO_TOP_ROWS
    return pixelBuffer+Internal::pxSize*((std::size_t) w*(h-bounds.y1)+bounds.x0);
#else
    return pixelBuffer+Internal::pxSize*((std::size_t) w*bounds.y0+bounds.x0);
#endif
}

EasyGifReader::FrameIterator::FrameIterator(const EasyGifReader *reader, Position position) {
    if (reader) {
        if (!((parentData = reader->data) && parentData->gif))
            throw Error::INVALID_OPERATION;
        w = parentData->gif->SWidth;
        h = parentData->gif->SHeight;
        switch (position) {
            case BEGIN:
                rewind();
                break;
            case END:
                index = parentData->gif->ImageCount;
                break;
            case LOOP_END:
                if (parentData->loopCount)
                    index = parentData->loopCount*parentData->gif->ImageCount;
                else
                    index = -1;
                break;
        }
    }
}

EasyGifReader::FrameIterator &EasyGifReader::FrameIterator::operator++() {
    nextFrame();
    return *this;
}

void EasyGifReader::FrameIterator::operator++(int) {
    nextFrame();
}

bool EasyGifReader::FrameIterator::operator==(const FrameIterator &other) const {
    return parentData == other.parentData && index == other.index;
}

bool EasyGifReader::FrameIterator::operator!=(const FrameIterator &other) const {
    return parentData != other.parentData || index != other.index;
}

const EasyGifReader::Frame &EasyGifReader::FrameIterator::operator*() const {
    return *this;
}

const EasyGifReader::Frame *EasyGifReader::FrameIterator::operator->() const {
    return this;
}

void EasyGifReader::FrameIterator::rewind() {
    index = -1;
    nextFrame();
}

EasyGifReader EasyGifReader::openFile(const char *filename) {
    int error = D_GIF_SUCCEEDED;
#if defined(_WIN32) && !defined(EASY_GIF_READER_NO_UTF8_FILENAME_SUPPORT)
    if (GifFileType *gif = DGifOpenFileHandle(Internal::openFileHandleUTF8Win(filename, O_RDONLY|O_BINARY, 0), &error)) {
#else
    if (GifFileType *gif = DGifOpenFileName(filename, &error)) {
#endif
        Internal *data = nullptr;
        try {
            data = new Internal;
        } catch (...) {
            DGifCloseFile(gif, nullptr);
            throw Error::OUT_OF_MEMORY;
        }
        data->gif = gif;
        return EasyGifReader(data);
    } else
        throw Internal::translateErrorCode(error);
}

int EasyGifReader::Internal::memoryRead(GifFileType *gif, GifByteType *outData, int size) {
    Internal *data = reinterpret_cast<Internal *>(gif->UserData);
    std::size_t realSize = data->memory.remainingSize < (std::size_t) size ? data->memory.remainingSize : (std::size_t) size;
    if (realSize) {
        std::memcpy(outData, data->memory.dataPtr, realSize);
        data->memory.remainingSize -= realSize;
        data->memory.dataPtr = reinterpret_cast<const GifByteType *>(data->memory.dataPtr)+realSize;
    }
    return (int) realSize;
}

EasyGifReader EasyGifReader::openMemory(const void *buffer, std::size_t size) {
    Internal *data = nullptr;
    try {
        data = new Internal;
    } catch (...) {
        throw Error::OUT_OF_MEMORY;
    }
    int error = D_GIF_SUCCEEDED;
    data->memory.dataPtr = buffer;
    data->memory.remainingSize = size;
    if ((data->gif = DGifOpen(data, &Internal::memoryRead, &error)))
        return EasyGifReader(data);
    else {
        delete data;
        throw Internal::translateErrorCode(error);
    }
}

int EasyGifReader::Internal::customRead(GifFileType *gif, GifByteType *outData, int size) {
    Internal *data = reinterpret_cast<Internal *>(gif->UserData);
    return (int) (*data->custom.readFunction)(outData, (std::size_t) size, data->custom.userPtr);
}

EasyGifReader EasyGifReader::openCustom(std::size_t (*readFunction)(void *outData, std::size_t size, void *userPtr), void *userPtr) {
    Internal *data = nullptr;
    try {
        data = new Internal;
    } catch (...) {
        throw Error::OUT_OF_MEMORY;
    }
    int error = D_GIF_SUCCEEDED;
    data->custom.readFunction = readFunction;
    data->custom.userPtr = userPtr;
    if ((data->gif = DGifOpen(data, &Internal::customRead, &error)))
        return EasyGifReader(data);
    else {
        delete data;
        throw Internal::translateErrorCode(error);
    }
}

int EasyGifReader::FrameBounds::width() const {
    return x1-x0;
}

int EasyGifReader::FrameBounds::height() const {
    return y1-y0;
}

bool EasyGifReader::Internal::readLoopExtension(int &loopCount, const ExtensionBlock *extensionBlocks, int extensionBlockCount) {
    for (; --extensionBlockCount > 0; ++extensionBlocks) {
        if (
            extensionBlocks[0].Function == 0xff &&
            extensionBlocks[0].ByteCount == 11 &&
            (!std::memcmp(extensionBlocks[0].Bytes, "NETSCAPE2.0", 11) || !std::memcmp(extensionBlocks[0].Bytes, "ANIMEXTS1.0", 11)) &&
            extensionBlocks[1].Function == 0x00 &&
            extensionBlocks[1].ByteCount == 3 &&
            extensionBlocks[1].Bytes[0] == 0x01
        ) {
            loopCount = (unsigned) extensionBlocks[1].Bytes[1]|(unsigned) extensionBlocks[1].Bytes[2]<<8;
            return true;
        }
    }
    return false;
}

GraphicsControlBlock EasyGifReader::Internal::readGCBExtension(const ExtensionBlock *extensionBlocks, int extensionBlockCount) {
    GraphicsControlBlock gcb;
    gcb.DisposalMode = DISPOSAL_UNSPECIFIED;
    gcb.UserInputFlag = 0;
    gcb.DelayTime = 0;
    gcb.TransparentColor = NO_TRANSPARENT_COLOR;
    for (int i = extensionBlockCount; i-- && !(extensionBlocks[i].Function == GRAPHICS_EXT_FUNC_CODE && DGifExtensionToGCB(extensionBlocks[i].ByteCount, extensionBlocks[i].Bytes, &gcb) == GIF_OK););
    // Reserved disposal mode 4 is interpreted the same way as DISPOSE_PREVIOUS by Chrome because of some old files and documentations using it that way
    if (gcb.DisposalMode == 4)
        gcb.DisposalMode = DISPOSE_PREVIOUS;
    return gcb;
}

EasyGifReader::EasyGifReader() : data(nullptr) { }

EasyGifReader::EasyGifReader(Internal *data) : data(data) {
    if (DGifSlurp(data->gif) != GIF_OK) {
        Error error = Internal::translateErrorCode(data->gif->Error);
        DGifCloseFile(data->gif, nullptr);
        delete data;
        throw error;
    }
    int loopExtensionValue = 0;
    if (
        Internal::readLoopExtension(loopExtensionValue, data->gif->ExtensionBlocks, data->gif->ExtensionBlockCount) ||
        (data->gif->ImageCount > 0 && Internal::readLoopExtension(loopExtensionValue, data->gif->SavedImages[0].ExtensionBlocks, data->gif->SavedImages[0].ExtensionBlockCount))
    ) {
        // The value in the loop extension is the number of repetitions after the first playthrough (0 = infinite)
        data->loopCount = loopExtensionValue ? loopExtensionValue+1 : 0;
    } else
        data->loopCount = 1;
    std::size_t frameArea = (std::size_t) data->gif->SWidth*(std::size_t) data->gif->SHeight;
    std::size_t prevFrameArea = 0;
    for (int i = 1; i < data->gif->ImageCount-1; ++i) {
        GraphicsControlBlock gcb = Internal::readGCBExtension(data->gif->SavedImages[i].ExtensionBlocks, data->gif->SavedImages[i].ExtensionBlockCount);
        if (gcb.DisposalMode == DISPOSE_PREVIOUS) {
            std::size_t area = (std::size_t) data->gif->SavedImages[i].ImageDesc.Width*(std::size_t) data->gif->SavedImages[i].ImageDesc.Height;
            if (area > prevFrameArea) {
                prevFrameArea = area;
                if (area == frameArea)
                    break;
            }
        }
    }
    data->pixelBufferSize = Internal::pxSize*(frameArea+prevFrameArea);
}

EasyGifReader::EasyGifReader(EasyGifReader &&orig) : data(orig.data) {
    orig.data = nullptr;
}

EasyGifReader::~EasyGifReader() {
    if (data) {
        DGifCloseFile(data->gif, nullptr);
        delete data;
    }
}

EasyGifReader &EasyGifReader::operator=(EasyGifReader &&orig) {
    if (this != &orig) {
        if (data) {
            DGifCloseFile(data->gif, nullptr);
            delete data;
        }
        data = orig.data;
        orig.data = nullptr;
    }
    return *this;
}

int EasyGifReader::width() const {
    return data->gif->SWidth;
}

int EasyGifReader::height() const {
    return data->gif->SHeight;
}

int EasyGifReader::frameCount() const {
    return data->gif->ImageCount;
}

int EasyGifReader::repeatCount() const {
    return data->loopCount;
}

bool EasyGifReader::repeatsInfinitely() const {
    return !data->loopCount;
}

EasyGifReader::FrameIterator EasyGifReader::begin() const {
    return FrameIterator(this, FrameIterator::BEGIN);
}

EasyGifReader::FrameIterator EasyGifReader::end() const {
    return FrameIterator(this, FrameIterator::END);
}

EasyGifReader::FrameIterator EasyGifReader::loopEnd() const {
    return FrameIterator(this, FrameIterator::LOOP_END);
}

#endif // EASY_GIF_READER_IMPLEMENTATION
