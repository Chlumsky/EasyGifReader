
# EasyGifReader

EasyGifReader is a single-header C++ library that aims to simplify reading an animated GIF file. It is built on top of and **depends on giflib**. While giflib does decode the binary format of the GIF file and converts it to structured data, there is still a lot left to do to make sense of this data before the animation can be presented, such as:

- Dealing with **indexed color** bitmaps and color maps.
- Compositing **partial frames** - ones that do not cover the entire area of the GIF.
- Correctly handling frame **disposal modes** - an optimization that allows each frame to use prior frames as its basis in multiple ways.
- Resolving **transparency**.
- Parsing **loop count** information from extension blocks.

Some of the data in a GIF file is ambiguous or interpreted inconsistently across software. In these cases, as long as the file is valid, the library replicates the behavior of Google **Chrome**, which can be considered the industry standard due to its status as the largest web browser. If you find a valid GIF file that behaves differently in Chrome, please report it as a bug.

## Installation

To use this single-header library in your project, first make sure that **giflib** 5 is available in the include path and is being linked. Then, add `EasyGifReader.h` to your include path, and in exactly one of your source files, define `EASY_GIF_READER_IMPLEMENTATION` before including it, to compile it.

## Usage

Using the `EasyGifReader` class is very straightforward and intuitive. The following example demonstrates how a GIF file can be loaded, and each of its frames inspected.

```c++
try {
    EasyGifReader gif = EasyGifReader::openFile("animation.gif");
    int frameCount = gif.frameCount();
    int width = gif.width();
    int height = gif.height();
    bool loop = gif.repeatsInfinitely();
    for (const EasyGifReader::Frame &frame : gif) {
        const EasyGifReader::PixelComponent *framePixels = frame.pixels();
        double frameDuration = frame.duration().seconds();
        // TODO display framePixels for frameDuration seconds
    }
} catch (EasyGifReader::Error gifError) {
    logError("Reading GIF file failed");
}
```

To clarify, `framePixels` is an array of `width*height` pixels, each consisting of 4 components (bytes) in the RGBA order. Due to limitations of the GIF format, the alpha component will always be either `0xFF` or `0x00`.

Iterating from `begin()` to `end()` goes through each frame once. To play the animation as many times as specified by the file, iterate until `loopEnd()` instead (which is never reached if it repeats infinitely). The number of times is returned by `repeatCount()` and includes the first playthrough, so it is 1 for a file that does not loop, and 0 if the animation repeats infinitely.
