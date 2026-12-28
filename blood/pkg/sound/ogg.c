// Ogg Vorbis decoding for the Blood sound package. libvorbisfile stays C because
// OggVorbis_File cannot be expressed as a Blood value; the rest of the package
// builds and calls OpenAL itself.
#include <stdlib.h>
#include <stdint.h>
#include <vorbis/vorbisfile.h>

typedef struct SndOgg {
    unsigned char *data;
    long bytes;
    long frames;
    int rate;
    int channels;
} SndOgg;

SndOgg *snd_ogg_open(const char *path) {
    OggVorbis_File vf;
    if (ov_fopen(path, &vf) != 0) return NULL;
    vorbis_info *vi = ov_info(&vf, -1);
    if (vi == NULL || vi->channels < 1 || vi->channels > 2 || vi->rate <= 0) {
        ov_clear(&vf);
        return NULL;
    }
    size_t cap = 65536;
    size_t len = 0;
    unsigned char *buf = malloc(cap);
    if (buf == NULL) {
        ov_clear(&vf);
        return NULL;
    }
    for (;;) {
        if (cap - len < 4096) {
            size_t ncap = cap * 2;
            unsigned char *nbuf = realloc(buf, ncap);
            if (nbuf == NULL) {
                free(buf);
                ov_clear(&vf);
                return NULL;
            }
            buf = nbuf;
            cap = ncap;
        }
        int bitstream = 0;
        long got = ov_read(&vf, (char *)(buf + len), (int)(cap - len), 0, 2, 1, &bitstream);
        if (got == 0) break;
        if (got < 0) {
            free(buf);
            ov_clear(&vf);
            return NULL;
        }
        len += (size_t)got;
    }
    SndOgg *out = malloc(sizeof(*out));
    if (out == NULL) {
        free(buf);
        ov_clear(&vf);
        return NULL;
    }
    out->data = buf;
    out->bytes = (long)len;
    out->rate = (int)vi->rate;
    out->channels = vi->channels;
    out->frames = (long)(len / (size_t)(2 * vi->channels));
    ov_clear(&vf);
    return out;
}

long snd_ogg_bytes(const SndOgg *o) { return o->bytes; }
long snd_ogg_frames(const SndOgg *o) { return o->frames; }
int snd_ogg_rate(const SndOgg *o) { return o->rate; }
int snd_ogg_channels(const SndOgg *o) { return o->channels; }

void snd_ogg_copy(const SndOgg *o, void *dst) {
    if (o->bytes > 0) __builtin_memcpy(dst, o->data, (size_t)o->bytes);
}

void snd_ogg_free(SndOgg *o) {
    if (o != NULL) {
        free(o->data);
        free(o);
    }
}
