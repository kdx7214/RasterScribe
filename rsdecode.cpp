#include <cstdio>
#include <cstdint>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
}
int main(int argc, char **argv) {
    if (argc != 2) {
        std::fprintf(stderr, "Usage: rsdecode input.idx|input.sup\n");
        return 1;
    }
    AVFormatContext *format = nullptr;
    AVCodecContext *ctx = nullptr;
    AVPacket *packet = nullptr;
    int status = 1;
    int stream = -1;
    unsigned packets = 0, events = 0, errors = 0;
    const AVCodec *codec = nullptr;
    int ret = avformat_open_input(&format, argv[1], nullptr, nullptr);
    if (ret < 0) goto cleanup;
    ret = avformat_find_stream_info(format, nullptr);
    if (ret < 0) goto cleanup;
    stream = av_find_best_stream(format, AVMEDIA_TYPE_SUBTITLE, -1, -1, &codec, 0);
    if (stream < 0) { ret = stream; goto cleanup; }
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
        av_packet_unref(packet);
    }
    std::printf("Packets=%u events=%u decode_errors=%u\n", packets, events, errors);
    if (ret == AVERROR_EOF) { status = errors ? 1 : 0; ret = 0; }
cleanup:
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
