#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <vector>
#include <cerrno>
#include <chrono>
#include <string>
#include <filesystem>
#include <inttypes.h>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
}
// FFmpeg bitmap palettes contain native-endian 0xAARRGGBB entries.
static bool export_rect(const std::string &path, const AVSubtitleRect *r) {
    if (r->type != SUBTITLE_BITMAP || !r->data[0] || !r->data[1] ||
        r->w <= 0 || r->h <= 0 || r->linesize[0] < r->w ||
        r->nb_colors <= 0 || r->nb_colors > 256) return false;
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = std::fprintf(f, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", r->w, r->h) > 0;
    for (int y = 0; y < r->h && ok; ++y) {
        const uint8_t *row = r->data[0] + size_t(y) * r->linesize[0];
        for (int x = 0; x < r->w; ++x) {
            if (row[x] >= r->nb_colors) { ok = false; break; }
            uint32_t p;
            std::memcpy(&p, r->data[1] + 4 * row[x], 4);
            uint8_t rgba[] = {uint8_t(p >> 16), uint8_t(p >> 8), uint8_t(p), uint8_t(p >> 24)};
            if (std::fwrite(rgba, 1, 4, f) != 4) { ok = false; break; }
        }
    }
    if (std::fclose(f)) ok = false;
    return ok;
}

int main(int argc, char **argv) {
    int track = 0;
    unsigned max_cues = 0;
    bool limited = false;
    const char *input = nullptr;
    const char *export_dir = nullptr;
    const char *analyzeduration = nullptr;
    const char *probesize = nullptr;
    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (!std::strcmp(arg, "--export")) {
            if (++i >= argc) { input = nullptr; break; }
            export_dir = argv[i];
        } else if (!std::strcmp(arg, "--track") || !std::strcmp(arg, "--analyzeduration") ||
            !std::strcmp(arg, "--probesize") || !std::strcmp(arg, "--max-cues")) {
            if (++i >= argc) { input = nullptr; break; }
            char *end = nullptr;
            errno = 0;
            long long n = std::strtoll(argv[i], &end, 10);
            if (errno || !*argv[i] || *end || n < 0 ||
                (!std::strcmp(arg, "--track") && (n == 0 || n > INT_MAX)) ||
                (!std::strcmp(arg, "--max-cues") && (n == 0 || n > UINT_MAX)) ||
                (!std::strcmp(arg, "--probesize") && n < 32)) {
                std::fprintf(stderr, "Invalid value for %s\n", arg);
                return 1;
            }
            if (!std::strcmp(arg, "--track")) track = int(n);
            else if (!std::strcmp(arg, "--analyzeduration")) analyzeduration = argv[i];
            else if (!std::strcmp(arg, "--max-cues")) max_cues = unsigned(n);
            else probesize = argv[i];
        } else if (!input && arg[0] != '-') input = arg;
        else { input = nullptr; break; }
    }
    if (!input) {
        std::fprintf(stderr, "Usage: rsdecode [--track N] [--analyzeduration us] [--probesize bytes] [--export directory] [--max-cues N] input\n");
        return 1;
    }
    AVFormatContext *format = nullptr;
    AVCodecContext *ctx = nullptr;
    AVPacket *packet = nullptr;
    int status = 1;
    unsigned cues = 0, timing_errors = 0, export_errors = 0;
    unsigned pending = 0;
    int64_t pending_start = 0;
    FILE *manifest = nullptr;
    auto finish_cue = [&](unsigned cue, int64_t start, int64_t end) {
        if (end <= start) {
            ++timing_errors;
            std::fprintf(stderr, "Invalid or unresolved timing for cue %u\n", cue);
            return;
        }
        std::printf("Cue %u start_us=%" PRId64 " end_us=%" PRId64 "\n", cue, start, end);
        if (manifest && std::fprintf(manifest, "cue\t%u\t%" PRId64 "\t%" PRId64 "\n", cue, start, end) < 0)
            ++export_errors;
    };
    auto last_status = std::chrono::steady_clock::now();
    int64_t position = AV_NOPTS_VALUE;
    bool decoding = false;
    int stream = -1;
    unsigned packets = 0, events = 0, errors = 0;
    const AVCodec *codec = nullptr;
    std::vector<int> tracks;
    AVDictionary *options = nullptr;
    if (analyzeduration) av_dict_set(&options, "analyzeduration", analyzeduration, 0);
    if (probesize) av_dict_set(&options, "probesize", probesize, 0);
    std::fprintf(stderr, "Opening input...\n");
    int ret = avformat_open_input(&format, input, nullptr, &options);
    av_dict_free(&options);
    if (ret < 0) goto cleanup;
    std::fprintf(stderr, "Analyzing streams...\n");
    ret = avformat_find_stream_info(format, nullptr);
    if (ret < 0) goto cleanup;
    for (unsigned i = 0; i < format->nb_streams; ++i)
        if (format->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_SUBTITLE)
            tracks.push_back(int(i));
    if (tracks.empty()) {
        std::fprintf(stderr, "No subtitle tracks found.\n");
        goto cleanup;
    }
    if (tracks.size() > 1) {
        std::fprintf(stderr,
            "Note: This file contains multiple subtitle tracks.\n"
            "Other tracks may contain supplemental or forced subtitles,\n"
            "even if they are not marked as forced.\n"
            "Check whether additional tracks are needed.\n");
    }
    if (!track && tracks.size() > 1) {
        std::printf("Multiple subtitle tracks found:\n");
        for (size_t i = 0; i < tracks.size(); ++i) {
            const AVStream *st = format->streams[tracks[i]];
            const AVDictionaryEntry *lang = av_dict_get(st->metadata, "language", nullptr, 0);
            const AVDictionaryEntry *title = av_dict_get(st->metadata, "title", nullptr, 0);
            const auto id = st->codecpar->codec_id;
            std::printf("Track %zu: %s %s default=%s forced=%s %s%s\n",
                i+1, lang ? lang->value : "und", avcodec_get_name(id),
                st->disposition & AV_DISPOSITION_DEFAULT ? "yes" : "no",
                st->disposition & AV_DISPOSITION_FORCED ? "yes" : "no",
                title ? title->value : "",
                id == AV_CODEC_ID_DVD_SUBTITLE || id == AV_CODEC_ID_HDMV_PGS_SUBTITLE ? "" : " [unsupported]");
        }
        std::printf("Specify --track N.\n");
        status = 0;
        goto cleanup;
    }
    if (!track) track = 1;
    if (size_t(track) > tracks.size()) {
        std::fprintf(stderr, "Invalid subtitle track: %d\n", track);
        goto cleanup;
    }
    stream = tracks[track-1];
    if (format->streams[stream]->codecpar->codec_id != AV_CODEC_ID_DVD_SUBTITLE &&
        format->streams[stream]->codecpar->codec_id != AV_CODEC_ID_HDMV_PGS_SUBTITLE) {
        std::fprintf(stderr, "Unsupported subtitle format.\n");
        goto cleanup;
    }
    codec = avcodec_find_decoder(format->streams[stream]->codecpar->codec_id);
    if (!codec) { ret = AVERROR_DECODER_NOT_FOUND; goto cleanup; }
    ctx = avcodec_alloc_context3(codec);
    if (!ctx) { ret = AVERROR(ENOMEM); goto cleanup; }
    ret = avcodec_parameters_to_context(ctx, format->streams[stream]->codecpar);
    if (ret < 0) goto cleanup;
    ctx->pkt_timebase = format->streams[stream]->time_base;
    ret = avcodec_open2(ctx, codec, nullptr);
    if (ret < 0) goto cleanup;
    packet = av_packet_alloc();
    if (!packet) { ret = AVERROR(ENOMEM); goto cleanup; }
    if (export_dir) {
        std::error_code ec;
        if (!std::filesystem::create_directory(export_dir, ec)) {
            std::fprintf(stderr, "Export directory must be new and its parent must exist: %s\n", export_dir);
            goto cleanup;
        }
        manifest = std::fopen((std::string(export_dir) + "/cues.tsv").c_str(), "w");
        if (!manifest) { std::perror("cues.tsv"); goto cleanup; }
    }
    std::printf("Decoder: %s; initial canvas: %dx%d\n", codec->name, ctx->width, ctx->height);
    std::fprintf(stderr, "Decoding track %d (%s)...\n", track, codec->name);
    decoding = true;
    while ((ret = av_read_frame(format, packet)) >= 0) {
        if (packet->stream_index == stream) {
            ++packets;
            AVSubtitle sub{};
            int got = 0;
            int decoded = avcodec_decode_subtitle2(ctx, &sub, &got, packet);
            if (decoded < 0) {
                ++errors;
                std::fprintf(stderr, "Decode error at packet %u: %d\n", packets, decoded);
            } else if (got) {
                ++events;
                int64_t base = sub.pts;
                if (base == AV_NOPTS_VALUE && packet->pts != AV_NOPTS_VALUE)
                    base = av_rescale_q(packet->pts, ctx->pkt_timebase, AV_TIME_BASE_Q);
                if (base == AV_NOPTS_VALUE) {
                    ++timing_errors;
                    std::fprintf(stderr, "Missing timestamp at event %u\n", events);
                    if (pending) { ++timing_errors; pending = 0; }
                } else {
                    int64_t start = base + int64_t(sub.start_display_time) * 1000;
                    if (pending) {
                        finish_cue(pending, pending_start, start);
                        pending = 0;
                    }
                    if (sub.num_rects && (!max_cues || cues < max_cues)) {
                        ++cues;
                        if (manifest) {
                            for (unsigned i = 0; i < sub.num_rects; ++i) {
                                const AVSubtitleRect *r = sub.rects[i];
                                std::string name = "cue_" + std::to_string(cues) + "_rect_" + std::to_string(i) + ".pam";
                                if (!export_rect(std::string(export_dir) + "/" + name, r)) {
                                    ++export_errors;
                                    std::fprintf(stderr, "Failed to export %s\n", name.c_str());
                                }
                                if (std::fprintf(manifest, "rect\t%u\t%u\t%d\t%d\t%d\t%d\t%d\t%d\t%s\n",
                                    cues, i, ctx->width, ctx->height, r->x, r->y, r->w, r->h, name.c_str()) < 0)
                                    ++export_errors;
                            }
                        }
                        if (sub.end_display_time == UINT32_MAX || ctx->codec_id == AV_CODEC_ID_HDMV_PGS_SUBTITLE) {
                            pending = cues;
                            pending_start = start;
                        } else finish_cue(cues, start, base + int64_t(sub.end_display_time) * 1000);
                    }
                }
                std::printf("Event %u canvas=%dx%d packet_pts=", events, ctx->width, ctx->height);
                if (packet->pts == AV_NOPTS_VALUE) std::printf("unknown");
                else std::printf("%.6f", packet->pts * av_q2d(ctx->pkt_timebase));
                std::printf(" subtitle_pts=");
                if (sub.pts == AV_NOPTS_VALUE) std::printf("unknown");
                else std::printf("%.6f", sub.pts / 1000000.0);
                std::printf(" offsets_ms=%u..%u rectangles=%u\n",
                    sub.start_display_time, sub.end_display_time, sub.num_rects);
                for (unsigned i = 0; i < sub.num_rects; ++i) {
                    const AVSubtitleRect *r = sub.rects[i];
                    std::printf("  rect %u: x=%d y=%d w=%d h=%d colors=%d stride=%d type=%d\n",
                        i, r->x, r->y, r->w, r->h, r->nb_colors, r->linesize[0], int(r->type));
                }
            }
            avsubtitle_free(&sub);
        }
        if (packet->pts != AV_NOPTS_VALUE) {
            int64_t t = av_rescale_q(packet->pts,
                format->streams[packet->stream_index]->time_base, AV_TIME_BASE_Q);
            if (position == AV_NOPTS_VALUE || t > position) position = t;
        }
        auto now = std::chrono::steady_clock::now();
        if (now - last_status >= std::chrono::seconds(1)) {
            last_status = now;
            if (position != AV_NOPTS_VALUE) {
                double seconds = position / 1000000.0;
                if (format->start_time != AV_NOPTS_VALUE)
                    seconds -= format->start_time / 1000000.0;
                if (seconds < 0) seconds = 0;
                if (format->duration > 0) {
                    double percent = 100.0 * seconds / (format->duration / 1000000.0);
                    if (percent > 100) percent = 100;
                    std::fprintf(stderr, "Progress: %.1f%% | ", percent);
                }
                std::fprintf(stderr, "Position: %.1fs | ", seconds);
            }
            std::fprintf(stderr, "Events: %u | Errors: %u\n", events, errors);
        }
        av_packet_unref(packet);
        if (max_cues && cues >= max_cues && !pending) {
            limited = true;
            break;
        }
    }
    if (pending) {
        ++timing_errors;
        std::fprintf(stderr, "Cue %u has no closing event; end time unresolved.\n", pending);
    }
    if (manifest) {
        if (std::fclose(manifest)) ++export_errors;
        manifest = nullptr;
    }
    std::printf("Cues=%u timing_errors=%u export_errors=%u\n", cues, timing_errors, export_errors);
    std::printf("Packets=%u events=%u decode_errors=%u\n", packets, events, errors);
    if (limited) std::printf("Stopped at requested cue limit.\n");
    if (limited || ret == AVERROR_EOF) { status = (errors || timing_errors || export_errors) ? 1 : 0; ret = 0; }
cleanup:
    if (manifest) std::fclose(manifest);
    if (decoding) std::fprintf(stderr, "Decoding ended: %u events, %u errors.\n", events, errors);
    if (ret < 0) {
        char msg[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, msg, sizeof(msg));
        std::fprintf(stderr, "%s\n", msg);
    }
    av_packet_free(&packet);
    avcodec_free_context(&ctx);
    avformat_close_input(&format);
    return status;
}
