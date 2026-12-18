// Copyright (c) 2026 Patti'studio contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Owner report 2026-12-17: Freeze Frame shows a black picture. This follows
// TimelineDock::freezeFrame() step by step with mlt++ (the clip's XML, a
// new producer from it, a timeremap link with speed 0, the chain) and checks
// that every frame of the freeze clip shows the source frame at the playhead,
// not black, also after the chain goes through XML (save / undo / proxy).
//
//   g++ check_freeze_frame.cpp $(pkg-config --cflags --libs mlt++-7) -o check_freeze_frame
//   ./check_freeze_frame clip.mp4 [profile]
#include <Mlt.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

using namespace Mlt;

static double luma(Producer &p, int position, uint8_t *copy = nullptr)
{
    p.seek(position);
    std::unique_ptr<Frame> frame(p.get_frame());
    if (!frame || !frame->is_valid())
        return -1;
    mlt_image_format format = mlt_image_rgba;
    int w = 0, h = 0;
    const uint8_t *image = frame->get_image(format, w, h);
    if (!image || w <= 0 || h <= 0)
        return -1;
    // Sample a 160 x 90 grid whatever size the frame came at.
    double sum = 0;
    for (int y = 0; y < 90; ++y)
        for (int x = 0; x < 160; ++x) {
            const uint8_t *px = image + (size_t(y * h / 90) * w + size_t(x * w / 160)) * 4;
            sum += px[0] + px[1] + px[2];
            if (copy)
                memcpy(copy + (y * 160 + x) * 4, px, 4);
        }
    return sum / (160 * 90 * 3);
}

static double diff(const uint8_t *a, const uint8_t *b)
{
    double sum = 0;
    for (int i = 0; i < 160 * 90 * 4; ++i)
        sum += std::abs(int(a[i]) - int(b[i]));
    return sum / (160 * 90 * 4);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s clip [profile]\n", argv[0]);
        return 2;
    }
    Factory::init();
    Profile profile(argc > 2 ? argv[2] : "atsc_1080p_60");
    const int fps = int(std::lround(profile.fps()));
    int failures = 0;
    // As MLT.open() puts a clip on the timeline (a chain), and as a project
    // file or template can (a plain avformat producer).
    for (bool asChain : {true, false}) {
    std::unique_ptr<Producer> opened;
    if (asChain) {
        auto *c = new Chain(profile);
        Producer src(profile, "avformat", argv[1]);
        c->set_source(src);
        c->attach_normalizers();
        opened.reset(c);
    } else {
        opened.reset(new Producer(profile, "avformat", argv[1]));
    }
    Producer &clip = *opened;
    if (!clip.is_valid()) {
        fprintf(stderr, "cannot open %s\n", argv[1]);
        return 2;
    }
    printf("=== clip as %s\n", asChain ? "a chain" : "a plain producer");
    for (int playhead : {0, 2 * fps + 7, 5 * fps}) {
        // The timeline clip: the whole file, playhead inside it.
        Consumer xmlc(profile, "xml", "string");
        xmlc.set("no_meta", 1);
        xmlc.set("store", "shotcut");
        xmlc.connect(clip);
        xmlc.run();
        const char *xmlText = xmlc.get("string");
        if (!xmlText) {
            fprintf(stderr, "no XML from the clip\n");
            return 2;
        }
        std::string xml = xmlText;

        // TimelineDock::freezeFrame()
        Producer p(profile, "xml-string", xml.c_str());
        int frame_in = playhead, frame_out = frame_in + fps - 1;
        p.set("length", p.frames_to_time(fps * 3600 * 4, mlt_time_clock));
        p.set_in_and_out(frame_in, frame_out);
        // Patti'studio fix: a clip that is a plain producer (from a project
        // file or a template, not opened through MLT.open) is wrapped in a
        // chain first; Mlt::Chain(p) of a plain producer is not valid and
        // gave a black freeze clip.
        std::unique_ptr<Chain> made;
        if (p.type() == mlt_service_chain_type) {
            made.reset(new Chain(p));
        } else {
            if (asChain)
                printf("note: the clip came back from XML as a plain producer\n");
            Chain plain(p);
            printf("%s Mlt::Chain(plain producer) is %svalid\n", plain.is_valid() ? "note:" : "info:",
                   plain.is_valid() ? "" : "not ");
            made.reset(new Chain(profile));
            made->set_source(p);
            made->attach_normalizers();
            made->set("length", p.get("length"));
            made->set_in_and_out(frame_in, frame_out);
        }
        Chain &chain = *made;
        Link link("timeremap");
        link.set_profile(profile);
        link.set("shotcut:filter", "speedForward");
        link.set_in_and_out(frame_in, frame_out);
        link.anim_set("speed_map", 0, 0, 0, mlt_keyframe_discrete);
        chain.attach(link);
        int normalizers = 0;
        for (int i = 0; i < chain.link_count(); i++) {
            std::unique_ptr<Link> l(chain.link(i));
            if (l->is_valid() && l->get_int("_loader"))
                normalizers++;
            else
                break;
        }
        chain.move_link(chain.link_count() - 1, normalizers);

        // What insert() puts on the timeline: the chain as XML, loaded again.
        Consumer out(profile, "xml", "string");
        out.set("no_meta", 1);
        out.set("store", "shotcut");
        out.connect(chain);
        out.run();
        const char *chainText = out.get("string");
        std::string chainXml = chainText ? chainText : "";
        Producer inserted(profile, "xml-string", chainXml.c_str());

        uint8_t want[160 * 90 * 4], got[160 * 90 * 4];
        const double ref = luma(clip, playhead, want);
        for (auto *which : {&static_cast<Producer &>(chain), &inserted}) {
            const char *name = which == &inserted ? "after XML" : "chain";
            for (int f : {0, fps / 2, fps - 1}) {
                const double l = luma(*which, f, got);
                const double d = diff(want, got);
                const bool ok = l > 2 && d < 6;
                failures += !ok;
                printf("%s playhead %d, freeze frame %d (%s): luma %.1f (source %.1f), diff %.2f\n",
                       ok ? "PASS" : "FAIL", playhead, f, name, l, ref, d);
            }
        }
        // Owner report 2026-12-18: dragging the freeze clip longer on the
        // timeline played the video on from the frozen frame. Lengthen it
        // as a trim does (a longer out point) and it must stay frozen.
        {
            Producer longer(profile, "xml-string", chainXml.c_str());
            longer.set_in_and_out(longer.get_in(), longer.get_in() + 4 * fps - 1);
            for (int f : {fps, 2 * fps + 3, 4 * fps - 1}) {
                const double l = luma(longer, f, got);
                const double d = diff(want, got);
                const bool ok = l > 2 && d < 6;
                failures += !ok;
                printf("%s playhead %d, lengthened freeze frame %d: luma %.1f (source %.1f), diff %.2f\n",
                       ok ? "PASS" : "FAIL", playhead, f, l, ref, d);
            }
        }
        // Lengthened at the start as well (the left edge dragged earlier).
        if (playhead > fps) {
            Producer earlier(profile, "xml-string", chainXml.c_str());
            earlier.set_in_and_out(earlier.get_in() - fps, earlier.get_out());
            for (int f : {0, fps / 2, fps + 3}) {
                const double l = luma(earlier, f, got);
                const double d = diff(want, got);
                const bool ok = l > 2 && d < 6;
                failures += !ok;
                printf("%s playhead %d, freeze frame lengthened at the start %d: luma %.1f (source %.1f), diff %.2f\n",
                       ok ? "PASS" : "FAIL", playhead, f, l, ref, d);
            }
        }
        if (playhead == 2 * fps + 7 && getenv("SHOW_XML"))
            printf("--- inserted XML ---\n%s\n", chainXml.c_str());
    }
    }
    printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
