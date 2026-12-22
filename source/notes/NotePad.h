#pragma once
#include "plugins/NoteSurgeon.h"

// The window where you drag the notes.
namespace msg::fx
{
class NoteSurgeon::Panel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    enum Tool { Move, Length, Bend, Wobble, Drift, Size, Loud, Cut, kTools };

    Panel (NoteSurgeon& e, FxProcessor& p) : engine (e), proc (p),
        midiOut ("Drag MIDI", "Your tune as notes, so a synth can play it.", [this] { auto m = engine.midi (live(), engine.gridOf (valuesOf (proc))); return writeMidiFile (m, dragFile ("Note Surgeon tune.mid")); }),
        soundOut ("Drag vocal", "Your finished vocal as a sound file.", [this] { const auto s = engine.sheet(); if (s == nullptr) return juce::File(); const auto b = engine.render (valuesOf (proc)); return b.getNumSamples() > 0 ? writeWavFile (b, s->take->rate, dragFile ("Note Surgeon vocal.wav")) : juce::File(); })
    {
        static const char* names[] = { "Move", "Length", "Bend", "Wobble", "Drift", "Voice size", "Loudness", "Cut" };
        for (int i = 0; i < kTools; ++i)
        {
            auto* b = tools.add (new juce::TextButton (names[i])); b->setClickingTogglesState (true); b->setRadioGroupId (7002); b->setTooltip (help (i)); b->onClick = [this, i] { tool = i; note = {}; repaint(); }; add (*b);
        }
        tools[0]->setToggleState (true, juce::dontSendNotification);
        listen.onClick = [this] { if (engine.listening) engine.stopListening(); else engine.startListening(); note = {}; refresh(); };
        open.onClick = [this] { chooser = std::make_unique<juce::FileChooser> ("Pick a vocal", juce::File::getSpecialLocation (juce::File::userMusicDirectory), soundFiles()); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) take (c.getResult()); }); };
        play.onClick = [this] { if (engine.previewing) { engine.stopHearing(); return; } if (sheet == nullptr) return; double first = xToTime ((float) roll.getX()); bool any = false; for (size_t k = 0; k < picked.size(); ++k) if (picked[k] && ! any) { first = places[k].from; any = true; } engine.hearFrom (first, sheet->take->ranges.back().to); };
        undo.onClick = [this] { engine.undo(); refresh(); }; redo.onClick = [this] { engine.redo(); refresh(); };
        all.onClick = [this] { const bool on = ! somePicked() || std::find (picked.begin(), picked.end(), false) != picked.end(); std::fill (picked.begin(), picked.end(), on); repaint(); };
        reset.onClick = [this] { act ([] (std::vector<Note>& x, const Picked& on) { for (size_t k = 0; k < x.size(); ++k) if (on[k]) resetNote (x, (int) k); }, true); };
        tune.onClick = [this] { if (sheet == nullptr) return; engine.newTune (somePicked() ? picked : Picked (picked.size(), true), live(), rng); refresh(); };
        stutter.onClick = [this] { act ([] (std::vector<Note>& x, const Picked& on) { int next = 0; for (size_t k = 0; k < x.size(); ++k) if (on[k]) { if (next == 0) next = x[k].stutter == 1 ? 2 : x[k].stutter == 2 ? 3 : x[k].stutter == 3 ? 4 : x[k].stutter == 4 ? 6 : x[k].stutter == 6 ? 8 : 1; x[k].stutter = next; } }, false); };
        mute.onClick = [this] { act ([] (std::vector<Note>& x, const Picked& on) { int to = -1; for (size_t k = 0; k < x.size(); ++k) if (on[k]) { if (to < 0) to = x[k].mute ? 0 : 1; x[k].mute = to == 1; } }, false); };
        up.onClick = [this] { octave (12.0f); }; down.onClick = [this] { octave (-12.0f); };
        zoomIn.onClick = [this] { zoom (1.4, (float) roll.getCentreX()); }; zoomOut.onClick = [this] { zoom (1.0 / 1.4, (float) roll.getCentreX()); };
        play.setTooltip ("Hear it here while your DAW is stopped."); all.setTooltip ("Picks every note, so the next change goes to all of them."); reset.setTooltip ("Puts the picked notes back to how you sang them. With nothing picked it resets everything."); tune.setTooltip ("Writes a new melody for your words, always in key. Click until you like it."); stutter.setTooltip ("Chops the picked notes: 2, 3, 4, 6, 8 times, then off."); mute.setTooltip ("Turns the picked notes off or on."); up.setTooltip ("One octave higher."); down.setTooltip ("One octave lower."); zoomIn.setTooltip ("Look closer."); zoomOut.setTooltip ("See more.");
        listen.setTooltip ("Click it, then press play in your DAW. It records your vocal so it can find the notes."); open.setTooltip ("Use a sound file. It starts where your DAW is now.");
        for (auto* b : std::initializer_list<juce::Button*> { &listen, &open, &play, &undo, &redo, &all, &reset, &tune, &stutter, &mute, &up, &down, &midiOut, &soundOut, &zoomIn, &zoomOut }) add (*b);
        refresh(); fit(); startTimerHz (30);
    }

    void resized() override
    {
        auto r = getLocalBounds().withTrimmedRight (4); auto row = r.removeFromTop (34); for (int i = 0; i < kTools; ++i) tools[i]->setBounds (row.withLeft (row.getX() + (row.getWidth() + 6) * i / kTools).withRight (row.getX() + (row.getWidth() + 6) * (i + 1) / kTools - 6));
        r.removeFromTop (4); line = r.removeFromTop (24); auto z = line.removeFromRight (84); zoomOut.setBounds (z.removeFromLeft (40)); z.removeFromLeft (4); zoomIn.setBounds (z); r.removeFromTop (4);
        layRow (r.removeFromBottom (34), { &all, &reset, &tune, &stutter, &mute, &down, &up, &midiOut, &soundOut }, 6); r.removeFromBottom (6);
        layRow (r.removeFromBottom (34), { &listen, &open, &play, &undo, &redo }, 6); r.removeFromBottom (8);
        area = r; roll = r.reduced (3).withTrimmedLeft (44).withTrimmedTop (18); if (! fitted) fit();
    }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        g.setColour (colours::ink); g.setFont (font (15.0f, true)); g.drawFittedText (words(), line, juce::Justification::centredLeft, 1, 0.8f);
        const auto box = area.toFloat(); g.setColour (over ? colours::tealLt : colours::paper); g.fillRoundedRectangle (box, 12.0f);
        { juce::Graphics::ScopedSaveState save (g); juce::Path round; round.addRoundedRectangle (box, 12.0f); g.reduceClipRegion (round); if (sheet != nullptr) paintRoll (g); else paintEmpty (g); }
        g.setColour (colours::ink); g.drawRoundedRectangle (box.reduced (1.0f), 12.0f, over ? 4.0f : 2.5f);
    }

    //==========================================================================
    void mouseMove (const juce::MouseEvent& e) override { const int k = hit (e.position); if (k != hot) { hot = k; repaint (area); } setMouseCursor (k < 0 ? juce::MouseCursor::NormalCursor : tool == Cut ? juce::MouseCursor::CrosshairCursor : tool == Length ? juce::MouseCursor::LeftRightResizeCursor : tool == Move ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::UpDownResizeCursor); }
    void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint (area); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        refresh(); grabbed = -1; moving = false; axis = 0; band = {}; if (sheet == nullptr || ! area.contains (e.getPosition())) return;
        if (e.y < roll.getY()) { engine.hearFrom (xToTime (e.position.x), sheet->take->ranges.back().to); return; }
        const int k = hit (e.position); const bool more = e.mods.isShiftDown() || e.mods.isCommandDown();
        if (k < 0) { if (! more) std::fill (picked.begin(), picked.end(), false); start = e.position; banding = true; before = picked; repaint(); return; }
        if (tool == Cut) { cutAt (k, e.position.x); return; }
        if (more) picked[(size_t) k] = ! picked[(size_t) k]; else if (! picked[(size_t) k]) { std::fill (picked.begin(), picked.end(), false); picked[(size_t) k] = true; }
        grabbed = k; start = e.position; base = sheet->notes; const auto& pl = places[(size_t) k]; left = e.position.x < 0.5f * (timeToX (pl.from) + timeToX (pl.to)); engine.hearFrom (pl.from, pl.to); repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (banding) { band = juce::Rectangle<float> (start, e.position); for (size_t k = 0; k < picked.size(); ++k) picked[k] = before[k] || band.intersects (boxOf ((int) k)); repaint(); return; }
        if (grabbed < 0 || grabbed >= (int) base.size() || ! picked[(size_t) grabbed]) return;
        const auto d = e.position - start; if (! moving) { if (d.getDistanceFromOrigin() < 5.0f) return; moving = true; axis = std::abs (d.x) > std::abs (d.y) ? 1 : 2; engine.remember(); }
        apply (d, e.mods.isAltDown()); refresh();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (moving && grabbed >= 0 && grabbed < (int) places.size()) { engine.hearFrom (places[(size_t) grabbed].from, places[(size_t) grabbed].to); keepVisible (grabbed); }
        banding = moving = false; band = {}; grabbed = -1; bubble = {}; repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { const int k = tool == Cut ? -1 : hit (e.position); if (k < 0) return; engine.edit ([k] (std::vector<Note>& x) { resetNote (x, k); }); note = "Back to how you sang it."; refresh(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (sheet == nullptr) return;
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) { zoom (std::exp2 ((double) w.deltaY * 2.0), e.position.x); return; }
        if (e.mods.isAltDown()) { rowHeight = juce::jlimit (7.0f, 40.0f, rowHeight * std::exp2 (w.deltaY)); keepInside(); repaint(); return; }
        const float dx = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : e.mods.isShiftDown() ? w.deltaY : 0.0f; if (std::abs (dx) > 0.0f) from -= dx * 400.0 / perSecond; else top += w.deltaY * 120.0f / rowHeight; keepInside(); repaint();
    }
    void mouseMagnify (const juce::MouseEvent& e, float f) override { if (sheet != nullptr) zoom (f, e.position.x); }

    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && isSoundFile (f[0]); }
    void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { over = false; take (juce::File (f[0])); }

    juce::Rectangle<float> noteBox (int k) { refresh(); keepVisible (k); return boxOf (k); }      // scrolls to the note
    void pickTool (int t) { tools[t]->setToggleState (true, juce::sendNotification); }

private:
    static const char* help (int t)
    {
        static const char* k[] = { "Move: drag a note up or down to change the tune, or sideways to change the timing. Hold Alt to move freely.", "Length: drag the start or the end of a note.", "Bend: drag the left half to slide in, or the right half to fall off or rise at the end.", "Wobble: drag up for more vibrato, down for a flat robot note.", "Drift: drag down to straighten a note that wanders off, up to make it lean more.", "Voice size: drag up for a tiny voice, down for a giant.", "Loudness: drag up or down.", "Cut: click a note to cut it in two. Click the line between two touching notes to glue them." };
        return k[t];
    }
    juce::String words() const
    {
        switch (engine.status.load())
        {
            case WaitingForPlay: return "Now press play in your DAW and let the whole vocal run. Press stop when it is done.";
            case Hearing: return "Listening... Press stop in your DAW when the vocal is done.";
            case Thinking: return "Finding your notes...";
            case Failed: return "That file did not open. Try a WAV or MP3.";
            case Lost: return "The recording is missing on this computer. Your edits are safe. Click Listen and play the vocal again.";
            default: break;
        }
        return note.isNotEmpty() ? note : sheet == nullptr ? juce::String ("Works best on one dry voice, before reverb and delay.") : juce::String (help (tool));
    }
    void add (juce::Button& b) { b.setWantsKeyboardFocus (false); b.setMouseClickGrabsKeyboardFocus (false); addAndMakeVisible (b); }
    void take (const juce::File& f) { note = {}; engine.openFile (f, engine.songAt); refresh(); }
    notes::Live live() const { const auto v = valuesOf (proc); return liveOf (v.data()); }
    bool somePicked() const { return std::find (picked.begin(), picked.end(), true) != picked.end(); }
    void act (const std::function<void (std::vector<Note>&, const Picked&)>& f, bool allWhenNone)
    {
        if (sheet == nullptr) return;
        if (! somePicked() && ! allWhenNone) { note = "Pick a note first. Click one, or drag a box around a few."; repaint(); return; }
        const auto p = somePicked() ? picked : Picked (picked.size(), true); engine.edit ([&] (std::vector<Note>& x) { f (x, p); }); note = {}; refresh();
    }
    void octave (float by) { const auto v = live(); act ([v, by] (std::vector<Note>& x, const Picked& p) { for (size_t k = 0; k < x.size(); ++k) if (p[k]) x[k].pitch = juce::jlimit (12.0f, 115.0f, plain (x[k], v) + by); }, true); fitRows(); }
    // The pitch of a note before the knob that moves everything.
    static float plain (const Note& n, notes::Live v) { v.shift = 0.0f; v.steps = 0; v.jump = 0.0f; return notes::heardPitch (n, v); }
    // Back to how it was sung, as far as the neighbours leave room.
    static void resetNote (std::vector<Note>& x, int k)
    {
        auto& me = x[(size_t) k]; const double a = me.o0, b = me.o1; me.reset(); const bool l = k > 0, r = k + 1 < (int) x.size();
        if (l && me.o0 < x[(size_t) k - 1].o1) me.o0 = x[(size_t) k - 1].o1;
        if (r && me.o1 > x[(size_t) k + 1].o0) me.o1 = x[(size_t) k + 1].o0;
        if (me.o1 - me.o0 < 0.02) { me.o0 = a; me.o1 = b; }
    }

    //==========================================================================
    void cutAt (int k, float x)
    {
        // Close to the line between two notes: glue them.
        for (int q : { k - 1, k }) if (touching (sheet->notes, q) && std::abs (timeToX (places[(size_t) q].to) - x) < 6.0f && engine.join (q)) { note = "Glued."; refresh(); return; }
        const auto& n = sheet->notes[(size_t) k]; const auto& p = places[(size_t) k]; const double w = (xToTime (x) - p.from) / std::max (1.0e-6, p.to - p.from);
        note = engine.cut (k, n.s0 + w * (n.s1 - n.s0)) ? "Cut. Now you can move each half." : "That piece would be too small."; refresh();
    }
    void apply (juce::Point<float> d, bool freely)
    {
        const auto v = live(); const auto p = picked; const int k = grabbed; const auto& me = base[(size_t) k]; auto signedText = [] (double x, int places2) { return (x > 0 ? "+" : "") + juce::String (x, places2); };
        auto each = [&] (const std::function<void (Note&)>& f) { engine.change ([&] (std::vector<Note>& x) { x = base; for (size_t i = 0; i < x.size(); ++i) if (p[i]) f (x[i]); }); };
        const float step = -d.y; const auto& T = *sheet->take;
        switch (tool)
        {
            case Move:
                if (axis == 2)
                {
                    const float by = step / rowHeight, mine = plain (me, v);
                    if (freely) { each ([&] (Note& n) { n.pitch = juce::jlimit (12.0f, 115.0f, plain (n, v) + by); }); bubble = noteName (juce::roundToInt (mine + by)) + " " + signedText (100.0 * (mine + by - std::round (mine + by)), 0); break; }
                    if (v.scale > 1) { const float whole = std::round (mine + by) - std::round (mine); each ([&] (Note& n) { n.pitch = juce::jlimit (12.0f, 115.0f, std::round (plain (n, v)) + whole); }); bubble = noteName (juce::roundToInt (mine + whole)); break; }
                    const bool minor = v.scale == 1; const int steps = nearestDegree (v.key, minor, mine + by) - nearestDegree (v.key, minor, mine);
                    if (steps == 0) each ([] (Note&) {}); else each ([&] (Note& n) { n.pitch = juce::jlimit (12.0f, 115.0f, (float) (v.key + scaleStep (minor, nearestDegree (v.key, minor, plain (n, v)) + steps))); });
                    bubble = noteName (v.key + scaleStep (minor, nearestDegree (v.key, minor, mine) + steps));
                }
                else
                {
                    double by = d.x / perSecond; const auto grid2 = engine.gridOf (valuesOf (proc)); if (! freely) { const double want = me.o0 + by, snapped = notes::nearestLine (want, grid2); if (std::abs (snapped - want) * perSecond < 9.0) by = snapped - me.o0; }
                    engine.change ([&] (std::vector<Note>& x) { x = base; slide (x, p, by, T); by = x[(size_t) k].o0 - me.o0; }); bubble = signedText (by * 1000.0, 0) + " ms";
                }
                break;
            case Length: { double by = d.x / perSecond; if (! freely) { const double edge = left ? me.o0 : me.o1, s = notes::nearestLine (edge + by, engine.gridOf (valuesOf (proc))); if (std::abs (s - edge - by) * perSecond < 9.0) by = s - edge; } engine.change ([&] (std::vector<Note>& x) { x = base; stretch (x, k, left, by, T); by = x[(size_t) k].o1 - x[(size_t) k].o0; }); bubble = juce::String (by * 1000.0, 0) + " ms long"; } break;
            case Bend: { float by = step / rowHeight; if (! freely) by = std::round (by); const float was = left ? me.bendIn : me.bendOut; by = juce::jlimit (-24.0f, 24.0f, was + by); const bool l = left; each ([&] (Note& n) { (l ? n.bendIn : n.bendOut) = by; }); bubble = signedText (by, freely ? 1 : 0) + " steps"; } break;
            case Wobble: { const float to = juce::jlimit (0.0f, 4.0f, me.wobble + step / 100.0f); each ([&] (Note& n) { n.wobble = to; }); bubble = juce::String (juce::roundToInt (to * 100)) + "%"; } break;
            case Drift: { const float to = juce::jlimit (0.0f, 4.0f, me.drift + step / 100.0f); each ([&] (Note& n) { n.drift = to; }); bubble = juce::String (juce::roundToInt (to * 100)) + "%"; } break;
            case Size: { const float to = juce::jlimit (-12.0f, 12.0f, me.size + step / 12.0f); each ([&] (Note& n) { n.size = to; }); bubble = signedText (to, 1); } break;
            case Loud: { const float to = juce::jlimit (-36.0f, 18.0f, me.gain + step / 8.0f); each ([&] (Note& n) { n.gain = to; }); bubble = signedText (to, 1) + " dB"; } break;
            default: break;
        }
        note = {};
    }

    //==========================================================================
    double xToTime (float x) const { return from + (x - (float) roll.getX()) / perSecond; }
    float timeToX (double t) const { return (float) roll.getX() + (float) ((t - from) * perSecond); }
    float noteToY (float n) const { return (float) roll.getY() + (top - n) * rowHeight; }
    void zoom (double by, float x) { const double t = xToTime (x); perSecond = juce::jlimit (4.0, 3000.0, perSecond * by); from = t - (x - (float) roll.getX()) / perSecond; keepInside(); repaint(); }
    void keepInside() { if (sheet == nullptr) return; const double see = roll.getWidth() / perSecond, a = sheet->take->ranges.front().from - 0.2, b = sheet->take->ranges.back().to + 0.2; from = juce::jlimit (a, std::max (a, b - see), from); top = juce::jlimit (24.0f + (float) roll.getHeight() / rowHeight, 116.0f, top); }
    void keepVisible (int k) { const auto b = boxOf (k); const float room = rowHeight * 1.5f, over1 = (float) roll.getY() + room - b.getY(), over2 = b.getBottom() - (float) roll.getBottom() + room; if (over1 > 0.0f) top += over1 / rowHeight; else if (over2 > 0.0f) top -= over2 / rowHeight; keepInside(); }
    void fitRows()
    {
        if (sheet == nullptr || sheet->notes.empty() || roll.isEmpty()) return;
        const auto v = live(); float lo = 200.0f, hi = 0.0f; for (auto& n : sheet->notes) { const float p = notes::heardPitch (n, v); lo = std::min (lo, p); hi = std::max (hi, p); }
        rowHeight = juce::jlimit (9.0f, 26.0f, (float) roll.getHeight() / (hi - lo + 6.0f)); top = 0.5f * (hi + lo) + 0.5f * (float) roll.getHeight() / rowHeight; keepInside();
    }
    void fit() { if (sheet == nullptr || roll.isEmpty()) return; fitted = true; const auto& r = sheet->take->ranges; const double first = sheet->notes.empty() ? r.front().from : sheet->notes.front().o0 - 0.1, len = std::min (9.0, r.back().to - first + 0.1); perSecond = roll.getWidth() / std::max (0.5, len); from = first; fitRows(); }

    juce::Rectangle<float> boxOf (int k) const { const auto& p = places[(size_t) k]; const float y = noteToY (notes::heardPitch (sheet->notes[(size_t) k], drawn)), h = std::max (12.0f, rowHeight * 1.1f); return { timeToX (p.from), y - h * 0.5f, std::max (3.0f, (float) ((p.to - p.from) * perSecond)), h }; }
    int hit (juce::Point<float> p) const { if (sheet == nullptr || ! roll.toFloat().contains (p)) return -1; for (int k = 0; k < (int) places.size() && k < (int) sheet->notes.size(); ++k) if (boxOf (k).contains (p)) return k; return -1; }

    void refresh()
    {
        const auto s = engine.sheet(); const auto v = valuesOf (proc); const auto g = engine.gridOf (v); drawn = liveOf (v.data());
        if (s != sheet || v != shownValues || std::abs (g.bpm - shownGrid.bpm) > 1.0e-4 || std::abs (g.zero - shownGrid.zero) > 1.0e-4)
        {
            const bool sameNotes = s != nullptr && sheet != nullptr && s->notes.size() == sheet->notes.size(); sheet = s; shownValues = v; shownGrid = g; places.clear(); spans.clear();
            if (sheet != nullptr) { notes::placeNotes (sheet->notes, g, places); notes::makeSpans (*sheet, places, spans); loudest = 1.0e-5f; for (float x : sheet->take->loud) loudest = std::max (loudest, x); } if (! sameNotes) { picked.assign (sheet != nullptr ? sheet->notes.size() : 0, false); hot = -1; grabbed = -1; moving = false; }
            repaint();
        }
        const int st = engine.status; const bool busy = st == Thinking, have = sheet != nullptr;
        listen.setButtonText (engine.listening ? "Done listening" : "Listen to my track"); listen.setToggleState (engine.listening, juce::dontSendNotification); play.setButtonText (engine.previewing ? "Stop" : "Play"); listen.setEnabled (! busy); open.setEnabled (! busy && ! engine.listening); play.setEnabled (have && ! engine.songPlaying && ! engine.listening);
        undo.setEnabled (engine.canUndo()); redo.setEnabled (engine.canRedo()); for (auto* b : std::initializer_list<juce::Button*> { &all, &reset, &tune, &stutter, &mute, &up, &down, &midiOut, &soundOut, &zoomIn, &zoomOut }) b->setEnabled (have);
        if (st != shownStatus) { shownStatus = st; repaint(); }
    }
    void timerCallback() override
    {
        const int n = engine.news;
        if (n != shownNews)
        {
            shownNews = n; if (const int k = engine.foundKey.exchange (-1); k >= 0) { setControl (proc, "key", (float) (k % 12)); setControl (proc, "scale", k >= 12 ? 1.0f : 0.0f); note = "Your song sounds like " + juce::String (keyNames()[(size_t) (k % 12)]) + (k >= 12 ? " minor" : " major") + ". If that is wrong, change it in Settings for all notes."; }
            refresh(); fit(); if (sheet != nullptr && sheet->notes.empty()) note = "I could not hear any notes. Try a louder, drier vocal.";
        }
        else refresh();
        if (! fitted) fit();
        const double now = engine.songPlaying ? engine.songAt.load() : engine.previewing ? engine.shownAt.load() : -1.0;
        if (std::abs (now - head) > 0.0) { head = now; if (head >= 0.0 && sheet != nullptr && grabbed < 0 && ! banding) { const double see = roll.getWidth() / perSecond; if (engine.songPlaying && (head < from || head > from + see * 0.92)) { from = head - see * 0.08; keepInside(); } } repaint (area); }
    }

    //==========================================================================
    void paintEmpty (juce::Graphics& g) const
    {
        const int st = engine.status; auto r = area.reduced (20); g.setColour (colours::ink);
        if (st == Empty || st == Failed || st == Lost)
        {
            auto mid = r.withSizeKeepingCentre (r.getWidth(), 190); g.setFont (font (24.0f, true)); g.drawText (st == Lost ? "I need to hear your vocal again" : "Let me hear your vocal", mid.removeFromTop (40), juce::Justification::centred); g.setFont (font (17.0f));
            for (auto* t : { "1. Put this on your vocal track, before reverb and echo.", "2. Click Listen to my track.", "3. Press play in your DAW. Press stop at the end.", "Or drop a sound file here." }) g.drawText (t, mid.removeFromTop (34), juce::Justification::centred);
        }
        else { g.setFont (font (24.0f, true)); g.drawText (st == WaitingForPlay ? "Press play in your DAW" : st == Hearing ? "Listening..." : "Finding your notes...", r, juce::Justification::centred); }
    }
    void paintRoll (juce::Graphics& g)
    {
        const auto r = roll.toFloat(); const auto& T = *sheet->take; const double endTime = xToTime (r.getRight());
        const int hi = (int) std::ceil (top) + 1, lo = (int) std::floor (top - r.getHeight() / rowHeight) - 1; const bool minor = drawn.scale == 1; const int moved = juce::roundToInt (drawn.shift);
        // Rows that are in the key are pink, the others are white.
        for (int n = lo; n <= hi; ++n)
        {
            const auto row = juce::Rectangle<float> (r.getX(), noteToY ((float) n + 0.5f), r.getWidth(), rowHeight); const bool in = drawn.scale > 1 || drawn.key + scaleStep (minor, nearestDegree (drawn.key, minor, (float) (n - moved))) == n - moved, home = in && drawn.scale < 2 && (((n - moved - drawn.key) % 12) + 12) % 12 == 0;
            g.setColour (home ? colours::pink.withAlpha (0.30f) : in ? colours::soft : colours::paper); g.fillRect (row); g.setColour (colours::ink.withAlpha (0.08f)); g.fillRect (row.withHeight (1.0f));
        }
        // Beats and bars. Click the strip at the top to hear it from there.
        { const auto strip = area.toFloat().withBottom (r.getY()); g.setColour (colours::tealLt); g.fillRect (strip); g.setColour (colours::ink); g.fillRect (strip.withTop (strip.getBottom() - 1.5f)); }
        const auto& gr = shownGrid; const double beat = 60.0 / gr.bpm; double each = gr.step; while (each * beat * perSecond < 11.0) each = each < 1.0 ? 1.0 : each * (each < 4.0 ? 4.0 : 2.0);
        for (double b = std::ceil ((from - gr.zero) / beat / each - 1.0e-6) * each;; b += each)
        {
            const double t = gr.zero + b * beat; if (t > endTime) break; const bool whole = std::abs (b - std::round (b)) < 1.0e-6, bar = whole && std::abs (std::remainder (b, 4.0)) < 1.0e-6; const float x = timeToX (t); g.setColour (colours::ink.withAlpha (bar ? 0.4f : whole ? 0.18f : 0.08f)); g.fillRect (x, r.getY(), bar ? 1.6f : 1.0f, r.getHeight());
            if (bar && b >= -1.0e-6) { g.setColour (colours::mute); g.setFont (font (12.0f, true)); g.drawText (juce::String ((int) std::lround (b / 4.0) + 1), juce::Rectangle<float> (x + 3.0f, r.getY() - 18.0f, 40.0f, 16.0f), juce::Justification::left); }
        }
        {
            juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (roll);
            for (size_t k = 0; k < sheet->notes.size() && k < places.size(); ++k)
            {
                const auto& n = sheet->notes[k]; const auto& p = places[k]; if (p.to < from || p.from > endTime) continue; const float x0 = timeToX (p.from), x1 = timeToX (p.to), y = noteToY (notes::heardPitch (n, drawn)), w = std::max (2.0f, x1 - x0); const float full = juce::jlimit (6.0f, 26.0f, rowHeight * 0.95f), lift = std::pow (10.0f, n.gain / 30.0f);
                // The blob: as thick as the voice is loud.
                juce::Path blob; const int m = juce::jlimit (4, 160, (int) (w / 2.5f)); std::vector<float> half ((size_t) m + 1);
                for (int i = 0; i <= m; ++i) { double q = (double) i / m; if (n.stutter > 1) q = i == m ? 1.0 : wrap1 (q * n.stutter) / n.stutter; const float l = T.loud[(size_t) T.frameAt (n.s0 + q * (n.s1 - n.s0))] / loudest, edge = std::min (1.0f, std::min ((float) i, (float) (m - i)) * w / (float) m / 4.0f); half[(size_t) i] = 1.0f + std::sqrt (edge) * full * 0.5f * juce::jlimit (0.18f, 1.25f, std::sqrt (l) * lift); }
                for (int i = 0; i <= m; ++i) { const float x = x0 + w * (float) i / (float) m, yy = y - half[(size_t) i]; if (i == 0) blob.startNewSubPath (x, yy); else blob.lineTo (x, yy); } for (int i = m; i >= 0; --i) blob.lineTo (x0 + w * (float) i / (float) m, y + half[(size_t) i]); blob.closeSubPath();
                const bool on = picked[k]; g.setColour (n.mute ? colours::mute.withAlpha (0.25f) : on ? colours::pink : n.changed() ? colours::yellow : colours::teal); g.fillPath (blob); g.setColour (colours::ink); g.strokePath (blob, juce::PathStrokeType (on || (int) k == hot ? 2.4f : 1.3f));
                if (n.stutter > 1) for (int s = 1; s < n.stutter; ++s) g.fillRect (x0 + w * (float) s / (float) n.stutter, y - full * 0.6f, 1.5f, full * 1.2f);
                if (w > 20.0f && rowHeight >= 11.0f) { g.setFont (font (11.5f, true)); g.setColour (colours::ink); g.drawText (noteName (juce::roundToInt (notes::heardPitch (n, drawn))) + (n.mute ? " off" : ""), juce::Rectangle<float> (x0 + 2.0f, y - full * 0.62f - 15.0f, std::max (w, 60.0f), 13.0f), juce::Justification::left, false); }
            }
            // The exact line you will hear.
            juce::Path curve; bool pen = false; int hint = 0; for (float x = r.getX(); x < r.getRight(); x += 1.5f) { const auto m = notes::Singer::look (*sheet, spans, drawn, xToTime (x), hint); if (! m.on || ! m.voiced || m.gain <= 0.0f || m.pitch <= 0.0f) { pen = false; continue; } const float y = noteToY (m.pitch); if (pen) curve.lineTo (x, y); else curve.startNewSubPath (x, y); pen = true; } g.setColour (colours::ink); g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
            if (! band.isEmpty()) { g.setColour (colours::pink.withAlpha (0.2f)); g.fillRect (band); g.setColour (colours::pink); g.drawRect (band, 1.5f); }
            if (head >= from && head <= endTime) { g.setColour (colours::pink); g.fillRect (timeToX (head) - 1.0f, r.getY(), 2.5f, r.getHeight()); }
            if (bubble.isNotEmpty() && grabbed >= 0 && grabbed < (int) places.size()) { const auto b = boxOf (grabbed); g.setFont (font (15.0f, true)); auto t = juce::Rectangle<float> (juce::jlimit (r.getX() + 4.0f, r.getRight() - 104.0f, b.getCentreX() - 50.0f), b.getY() - 42.0f < r.getY() ? b.getBottom() + 10.0f : b.getY() - 42.0f, 100.0f, 24.0f); g.setColour (colours::ink); g.fillRoundedRectangle (t, 8.0f); g.setColour (colours::yellow); g.drawText (bubble, t, juce::Justification::centred); }
        }
        // Note names on the left.
        const auto side = area.toFloat().withWidth ((float) (roll.getX() - area.getX())); g.setColour (colours::tealLt); g.fillRect (side); g.setColour (colours::ink); g.fillRect (side.getRight() - 1.5f, side.getY(), 1.5f, side.getHeight());
        for (int n = lo; n <= hi; ++n) { const bool in = drawn.scale > 1 || drawn.key + scaleStep (minor, nearestDegree (drawn.key, minor, (float) (n - moved))) == n - moved; if (! in || (rowHeight < 9.0f && ((n % 12) + 12) % 12 != 0)) continue; const float y = noteToY ((float) n); if (y < r.getY() + 6.0f || y > r.getBottom() - 6.0f) continue; g.setFont (font (12.0f, true)); g.drawText (noteName (n), juce::Rectangle<float> (side.getX(), y - 7.0f, side.getWidth() - 8.0f, 14.0f), juce::Justification::right); }
        const int st = engine.status; if (st == WaitingForPlay || st == Hearing || st == Thinking) { auto t = r.withSizeKeepingCentre (340.0f, 56.0f); g.setColour (colours::ink); g.fillRoundedRectangle (t, 14.0f); g.setColour (colours::yellow); g.setFont (font (20.0f, true)); g.drawText (st == WaitingForPlay ? "Press play in your DAW" : st == Hearing ? "Listening..." : "Finding your notes...", t, juce::Justification::centred); }
    }

    NoteSurgeon& engine; FxProcessor& proc; juce::OwnedArray<juce::TextButton> tools;
    juce::TextButton listen { "Listen to my track" }, open { "Open a sound" }, play { "Play" }, undo { "Undo" }, redo { "Redo" }, all { "Pick all" }, reset { "Reset" }, tune { "New tune" }, stutter { "Stutter" }, mute { "Mute" }, up { "Octave up" }, down { "Octave down" }, zoomIn { "+" }, zoomOut { "-" }; DragButton midiOut, soundOut; std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> area, roll, line; SheetPtr sheet; std::vector<notes::Place> places; std::vector<notes::Span> spans; notes::Live drawn; notes::Grid shownGrid; std::vector<float> shownValues; Picked picked, before; std::vector<Note> base;
    int tool = Move, hot = -1, grabbed = -1, axis = 0, shownStatus = -1, shownNews = 0; bool moving = false, banding = false, left = false, over = false, fitted = false; juce::Point<float> start; juce::Rectangle<float> band; juce::String note, bubble; double from = 0.0, perSecond = 100.0, head = -1.0; float top = 72.0f, rowHeight = 18.0f, loudest = 1.0f; juce::Random rng;
};
inline std::unique_ptr<juce::Component> NoteSurgeon::createExtra (FxProcessor& p) { return std::make_unique<Panel> (*this, p); }
} // namespace msg::fx
