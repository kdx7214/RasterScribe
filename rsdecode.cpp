#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <vector>
#include <cerrno>
#include <chrono>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
}
int main(int argc, char **argv) {
    int track = 0;
    const char *input = nullptr;
    const char *analyzeduration = nullptr;
    const char *probesize = nullptr;
    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (!std::strcmp(arg, "--track") || !std::strcmp(arg, "--analyzeduration") ||
            !std::strcmp(arg, "--probesize")) {
            if (++i >= argc) { input = nullptr; break; }
            char *end = nullptr;
            errno = 0;
            long long n = std::strtoll(argv[i], &end, 10);
            if (errno || !*argv[i] || *end || n < 0 ||
                (!std::strcmp(arg, "--track") && (n == 0 || n > INT_MAX)) ||
                (!std::strcmp(arg, "--probesize") && n < 32)) {
                std::fprintf(stderr, "Invalid value for %s\n", arg);
                return 1;
            }
            if (!std::strcmp(arg, "--track")) track = int(n);
            else if (!std::strcmp(arg, "--analyzeduration")) analyzeduration = argv[i];
            else probesize = argv[i];
        } else if (!input && arg[0] != '-') input = arg;
        else { input = nullptr; break; }
    }
    if (!input) {
        std::fprintf(stderr, "Usage: rsdecode [--track N] [--analyzeduration us] [--probesize bytes] input\n");
        return 1;
    }
    AVFormatContext *format = nullptr;
    AVCodecContext *ctx = nullptr;
    AVPacket *packet = nullptr;
    int status = 1;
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
    }
    std::printf("Packets=%u events=%u decode_errors=%u\n", packets, events, errors);
    if (ret == AVERROR_EOF) { status = errors ? 1 : 0; ret = 0; }
cleanup:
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
