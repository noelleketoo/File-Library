#include "io61.hh"
#include <sys/types.h>
#include <sys/stat.h>
#include <climits>
#include <cerrno>
#include <iostream>
#include <algorithm>

// io61.cc
//    YOUR CODE HERE!


// io61_file
//    Data structure for io61 file wrappers. Add your own stuff.

struct io61_file {
    int fd = -1;     // file descriptor
    static constexpr off_t bufsize = 8192;
    unsigned char cbuf[bufsize];
    int mode;
    off_t tag;
    off_t end_tag;
    off_t pos_tag;
};


// io61_fdopen(fd, mode)
//    Returns a new io61_file for file descriptor `fd`. `mode` is either
//    O_RDONLY for a read-only file or O_WRONLY for a write-only file.
//    You need not support read/write files.

io61_file* io61_fdopen(int fd, int mode) {
    assert(fd >= 0);
    io61_file* f = new io61_file;
    f->fd = fd;
    f->mode = mode;
    return f;
}


// io61_close(f)
//    Closes the io61_file `f` and releases all its resources.

int io61_close(io61_file* f) {
    io61_flush(f);
    int r = close(f->fd);
    delete f;
    return r;
}

ssize_t io61_fill(io61_file* f) {
    // Fill the read cache with new data, starting from file offset `end_tag`.
    // Only called for read caches.

    // Check invariants.
    assert(f->tag <= f->pos_tag && f->pos_tag <= f->end_tag);
    assert(f->end_tag - f->pos_tag <= f->bufsize);

    // Reset the cache to empty.
    f->tag = f->pos_tag = f->end_tag;
    // Read data.
    ssize_t n = read(f->fd, f->cbuf, f->bufsize);
    if (n >= 0) {
        f->end_tag = f->tag + n;
    }

    // Recheck invariants 
    assert(f->tag <= f->pos_tag && f->pos_tag <= f->end_tag);
    assert(f->end_tag - f->pos_tag <= f->bufsize);

    return n;
}


// io61_readc(f)
//    Reads a single (unsigned) byte from `f` and returns it. Returns EOF,
//    which equals -1, on end of file or error.
int io61_readc(io61_file* f) {
    // if curr position is at the end
    if (f->pos_tag == f->end_tag) {
        int result = io61_fill(f);
        // if buffer empty
        if (result < 0 || f->pos_tag == f->end_tag) {
            return -1;
        }
    }
 
    unsigned char c = f->cbuf[f->pos_tag - f->tag];
    ++f->pos_tag;
    return c;
}


// io61_read(f, buf, sz)
//    Reads up to `sz` bytes from `f` into `buf`. Returns the number of
//    bytes read on success. Returns 0 if end-of-file is encountered before
//    any bytes are read, and -1 if an error is encountered before any
//    bytes are read.
//
//    Note that the return value might be positive, but less than `sz`,e
//    if end-of-file or error is encountered before all `sz` bytes are read.
//    This is called a “short read.”

ssize_t io61_read(io61_file* f, unsigned char* buf, size_t sz) {
    // Check invariants.
    assert(f->tag <= f->pos_tag && f->pos_tag <= f->end_tag);
    assert(f->end_tag - f->pos_tag <= f->bufsize);

    size_t pos = 0;
    // while loop until end of file
    while (pos < sz) {
        // if buffer is empty
        if (f->pos_tag == f->end_tag) {
            io61_fill(f);
            if (f->pos_tag == f->end_tag) {
                break;
            }
        }

        size_t m = std::min(sz - pos, (size_t) (f->end_tag - f->pos_tag));
        memcpy(&buf[pos], &f->cbuf[f->pos_tag - f->tag], m);
        f->pos_tag += m;
        pos += m;
    }
    return pos;
}



// io61_writec(f)
//    Write a single character `c` to `f` (converted to unsigned char).
//    Returns 0 on success and -1 on error.

int io61_writec(io61_file* f, int c) {
    // if cache is full
    if (f->end_tag == f->tag + f->bufsize) {
        if (io61_flush(f) == -1) {
            return -1;
        }
    }
    // writing into curr position
    f->cbuf[f->pos_tag - f->tag] = static_cast<unsigned char>(c);
    ++f->pos_tag;
    ++f->end_tag;

    return 0;
}


// io61_write(f, buf, sz)
//    Writes `sz` characters from `buf` to `f`. Returns `sz` on success.
//    Can write fewer than `sz` characters when there is an error, such as
//    a drive running out of space. In this case io61_write returns the
//    number of characters written, or -1 if no characters were written
//    before the error occurred.

ssize_t io61_write(io61_file* f, const unsigned char* buf, size_t sz) {
    // checking invariants
    assert(f->tag <= f->pos_tag && f->pos_tag <= f->end_tag);
    assert(f->end_tag - f->pos_tag <= f->bufsize);

    size_t pos = 0;
    while (pos < sz) {
        // if buffer if full
        if (f->end_tag == f->tag + f->bufsize) { 
            if (io61_flush(f) == -1) {
                return pos; 
            }
        }
        // how many bytes in buffer
        size_t m = std::min(sz - pos, (size_t)(f->bufsize - (f->pos_tag - f->tag)));
        memcpy(&f->cbuf[f->pos_tag - f->tag], &buf[pos], m);
        pos += m;
        f->pos_tag += m;
        f->end_tag = std::max(f->end_tag, f->pos_tag); 
    }
    return pos; 
}

// io61_flush(f)
//    If `f` was opened write-only, `io61_flush(f)` forces a write of any
//    cached data written to `f`. Returns 0 on success; returns -1 if an error
//    is encountered before all cached data was written.
//
//    If `f` was opened read-only, `io61_flush(f)` returns 0. It may also
//    drop any data cached for reading.
int io61_flush(io61_file* f) {
    // if buffer is empty of read only
    if (f->mode == O_RDONLY || f->pos_tag == f->tag) {
        return 0; 
    }
    // calculating number of bytes written
    ssize_t diff = f->pos_tag - f->tag;
    unsigned char* buf_ptr = f->cbuf;
    ssize_t bytes = 0;
    // writing data into buffer
    while (bytes < diff) {
        ssize_t n = write(f->fd, buf_ptr + bytes, diff - bytes);
        if (n == -1) {
            // if error was from interrupt
            if (errno == EINTR) {
                continue; 
            }
            return -1; 
        }
        bytes += n;
    }
    // resetting buffer pointers
    f->end_tag = f->pos_tag = f->tag; 
    return 0;
}


// io61_seek(f, off)
//    Changes the file pointer for file `f` to `off` bytes into the file.
//    Returns 0 on success and -1 on failure.

// first checks if target is already in buffer
// if outside, need to flush or align depending on read/write mode
int io61_seek(io61_file* f, off_t off) {
    // check if within buffer range
    if (f->tag <= off && off < f->end_tag) {
        f->pos_tag = off;
        return 0;
    }
    
    // if not in buffer and read only
    if (f->mode == O_RDONLY) {
        // moving file to be aligned
        off_t aligned = off - (off % f->bufsize);
        off_t r = lseek(f->fd, aligned, SEEK_SET);
        if (r == -1) {
            return -1;
        }
        // resetting pointers to be aligned
        f->tag = f->end_tag = f->pos_tag = aligned;
        io61_fill(f);

        // if no data was read
        if (f->pos_tag == f->end_tag) {
            return -1;
        }

        f->pos_tag = off;
        return 0;
    // if in write mode
    } else if (f->mode == O_WRONLY) {
        // if flush failed
        if (io61_flush(f) == -1) {
            return -1; 
        }
        // seeking to offset
        off_t r = lseek(f->fd, off, SEEK_SET);
        if (r == -1) {
            return -1; 
        }
        // resetting pointers
        f->tag = f->end_tag = f->pos_tag = off;
        return 0;
    }
    return -1;
}



// You shouldn't need to change these functions.

// io61_open_check(filename, mode)
//    Opens the file corresponding to `filename` and returns its io61_file.
//    If `!filename`, returns either the standard input or the
//    standard output, depending on `mode`. Exits with an error message if
//    `filename != nullptr` and the named file cannot be opened.

io61_file* io61_open_check(const char* filename, int mode) {
    int fd;
    if (filename) {
        fd = open(filename, mode, 0666);
    } else if ((mode & O_ACCMODE) == O_RDONLY) {
        fd = STDIN_FILENO;
    } else {
        fd = STDOUT_FILENO;
    }
    if (fd < 0) {
        fprintf(stderr, "%s: %s\n", filename, strerror(errno));
        exit(1);
    }
    return io61_fdopen(fd, mode & O_ACCMODE);
}


// io61_fileno(f)
//    Returns the file descriptor associated with `f`.

int io61_fileno(io61_file* f) {
    return f->fd;
}


// io61_filesize(f)
//    Returns the size of `f` in bytes. Returns -1 if `f` does not have a
//    well-defined size (for instance, if it is a pipe).

off_t io61_filesize(io61_file* f) {
    struct stat s;
    int r = fstat(f->fd, &s);
    if (r >= 0 && S_ISREG(s.st_mode)) {
        return s.st_size;
    } else {
        return -1;
    }
}
