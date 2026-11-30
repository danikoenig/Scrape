#include "WaveformView.h"
#include "Colours.h"
#include <cmath>

using namespace ShooterColours;

namespace
{
    const juce::Colour waveDim { 0xff4a4d55 };
    const juce::Colour recRed  { 0xffff4d5e };
}

WaveformView::WaveformView (ScrapeProcessor& p) : processor (p)
{
    setPeaks (processor.getPeaks());
}

void WaveformView::setPeaks (WaveformPeaks newPeaks)
{
    const bool sameSample = newPeaks.numSourceSamples == peaks.numSourceSamples;
    peaks = std::move (newPeaks);
    if (! sameSample)
    { viewStart = 0.0f; viewSpan = 1.0f; zoomPk = {}; }
    else
        updateZoomPeaks();
    waveCache = {};
    repaint();
}

void WaveformView::setLive (WaveformPeaks livePeaks)
{
    live = std::move (livePeaks);
    waveCache = {};
    repaint();
}

void WaveformView::setRecording (bool r)
{
    if (recording == r)
        return;
    recording = r;
    if (r)
    { viewStart = 0.0f; viewSpan = 1.0f; zoomPk = {}; }
    if (! r)
        live = {};
    waveCache = {};
    repaint();
}

float WaveformView::startFrac() const
{
    return processor.apvts.getRawParameterValue (ParamIDs::start)->load();
}

float WaveformView::endFrac() const
{
    const float s = startFrac();
    const float l = processor.apvts.getRawParameterValue (ParamIDs::length)->load();
    return s + (1.0f - s) * l;
}

juce::Rectangle<float> WaveformView::waveArea() const
{
    return getLocalBounds().toFloat().reduced (10.0f, 0.0f).withTrimmedTop (22.0f).withTrimmedBottom (8.0f);
}

float WaveformView::xForFrac (float f) const
{
    auto a = waveArea();
    return a.getX() + a.getWidth() * (f - viewStart) / viewSpan;
}

float WaveformView::fracForX (float x) const
{
    auto a = waveArea();
    return juce::jlimit (0.0f, 1.0f, viewStart + viewSpan * (x - a.getX()) / juce::jmax (1.0f, a.getWidth()));
}

void WaveformView::setView (float start, float span)
{
    span = juce::jlimit (0.0f, 1.0f, span);
    if (span >= 0.9999f) { span = 1.0f; start = 0.0f; }
    start = juce::jlimit (0.0f, 1.0f - span, start);
    if (start == viewStart && span == viewSpan)
        return;
    viewStart = start;
    viewSpan = span;
    updateZoomPeaks();
    waveCache = {};
    repaint();
}

void WaveformView::updateZoomPeaks()
{
    if (! zoomed() || peaks.isEmpty())
    {
        zoomPk = {};
        return;
    }
    const int total = peaks.numSourceSamples;
    zoomPk = processor.getPeaksRange ((int) (viewStart * (float) total), (int) std::ceil ((viewStart + viewSpan) * (float) total),
                                      juce::jmax (2, (int) waveArea().getWidth()));
}

void WaveformView::zoomAt (float x, float factor)
{
    if (recording || peaks.isEmpty())
        return;
    auto a = waveArea();
    const float u = juce::jlimit (0.0f, 1.0f, (x - a.getX()) / juce::jmax (1.0f, a.getWidth()));
    const float anchor = viewStart + viewSpan * u;
    const float minSpan = juce::jmax (64.0f / (float) juce::jmax (1, peaks.numSourceSamples), 1.0e-5f);
    const float newSpan = juce::jlimit (minSpan, 1.0f, viewSpan * factor);
    setView (anchor - u * newSpan, newSpan);
}

void WaveformView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (recording || peaks.isEmpty())
    {
        Component::mouseWheelMove (e, w);
        return;
    }
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        zoomAt ((float) e.x, std::exp (-w.deltaY * 3.0f));
        return;
    }
    if (zoomed())
    {
        const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : -w.deltaY;
        setView (viewStart - d * viewSpan * 1.2f, viewSpan);
        return;
    }
    Component::mouseWheelMove (e, w);
}

void WaveformView::mouseMagnify (const juce::MouseEvent& e, float scaleFactor)
{
    if (scaleFactor > 0.0f)
        zoomAt ((float) e.x, 1.0f / scaleFactor);
}

WaveformView::Drag WaveformView::hitTestMarker (float x) const
{
    if (recording || peaks.isEmpty())
        return Drag::none;
    const float ds = std::abs (x - xForFrac (startFrac()));
    const float de = std::abs (x - xForFrac (endFrac()));
    constexpr float tol = 9.0f;
    if (ds <= tol && ds <= de) return Drag::start;
    if (de <= tol)             return Drag::end;
    return Drag::none;
}

void WaveformView::setParam (const char* id, float value)
{
    if (auto* prm = processor.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

void WaveformView::refresh()
{
    const float pp = processor.getPlayPosition();
    const float s = startFrac(), e = endFrac();
    const int ss = processor.getSliceSerial();
    if (pp != lastPlayPos || s != lastStart || e != lastEnd || ss != lastSliceSerial)
    {
        lastPlayPos = pp; lastStart = s; lastEnd = e; lastSliceSerial = ss;
        repaint();
    }
}

void WaveformView::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    g.setColour (inset);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (dragHover ? accent : (recording ? recRed.withAlpha (0.7f) : cardBorder));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, dragHover || recording ? 2.0f : 1.0f);

    const auto& pk = shown();
    if (pk.isEmpty())
    {
        g.setColour (textDim);
        g.setFont (juce::FontOptions (15.0f));
        g.drawFittedText (recording ? "Listening..." : "Browse, press REC while the page plays",
                          getLocalBounds().translated (0, -8), juce::Justification::centred, 1);
        g.setFont (juce::FontOptions (11.0f));
        g.drawFittedText (recording ? "" : "or drop an audio file here", getLocalBounds().translated (0, 14),
                          juce::Justification::centred, 1);
        return;
    }

    auto a = waveArea();
    const float mid = a.getCentreY();
    const float xs = recording ? a.getX() : xForFrac (startFrac());
    const float xe = recording ? a.getRight() : xForFrac (endFrac());
    const double totalSec = pk.sampleRate > 0.0 ? (double) pk.numSourceSamples / pk.sampleRate : 0.0;

    // Zeitleiste
    if (totalSec > 0.0)
    {
        static const double steps[] = { 0.0005, 0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 30.0, 60.0 };
        const double visStart = (double) viewStart * totalSec, visSec = (double) viewSpan * totalSec;
        double step = steps[16];
        for (double s : steps)
            if (visSec / s <= 12.0) { step = s; break; }

        g.setFont (juce::FontOptions (9.5f));
        const int decimals = step < 0.001 ? 4 : (step < 0.01 ? 3 : (step < 0.1 ? 2 : 1));
        for (auto k = (juce::int64) std::ceil (visStart / step - 1.0e-9); (double) k * step <= visStart + visSec + 1.0e-9; ++k)
        {
            const double t = (double) k * step;
            const float x = a.getX() + a.getWidth() * (float) ((t - visStart) / visSec);
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (x, a.getY(), 1.0f, a.getHeight());
            g.setColour (textDim);
            const auto label = step < 1.0 ? juce::String (t, decimals) + "s" : juce::String ((int) std::round (t)) + "s";
            g.drawText (label, juce::Rectangle<float> (x + 3.0f, 3.0f, 40.0f, 14.0f), juce::Justification::centredLeft);
        }
    }

    // Wellenform (auto-zoom fuer leise Aufnahmen)
    if (waveCache.isEmpty())
    {
        float peakMax = 0.0001f;
        for (size_t i = 0; i < pk.mins.size(); ++i)
            peakMax = juce::jmax (peakMax, std::abs (pk.mins[i]), std::abs (pk.maxs[i]));
        waveScale = juce::jmin (30.0f, 0.92f / peakMax);

        const auto& dp = (zoomed() && ! recording && ! zoomPk.isEmpty()) ? zoomPk : pk;
        const int n = (int) dp.mins.size();
        const float h = a.getHeight() * 0.5f;
        juce::Path top;
        top.startNewSubPath (a.getX(), mid);
        if (dp.perSample)
        {
            // Kurve durch die einzelnen Sample-Werte, Flaeche bis zur Mittellinie
            for (int i = 0; i < n; ++i)
                top.lineTo (a.getX() + a.getWidth() * (float) i / (float) juce::jmax (1, n - 1), mid - dp.maxs[(size_t) i] * waveScale * h);
            top.lineTo (a.getRight(), mid);
            top.closeSubPath();
            waveCache = top;
            waveStroke = {};
            for (int i = 0; i < n; ++i)
            {
                const float x = a.getX() + a.getWidth() * (float) i / (float) juce::jmax (1, n - 1);
                const float y = mid - dp.maxs[(size_t) i] * waveScale * h;
                if (i == 0) waveStroke.startNewSubPath (x, y); else waveStroke.lineTo (x, y);
                if (a.getWidth() / (float) juce::jmax (1, n - 1) > 7.0f)
                    waveStroke.addEllipse (x - 2.0f, y - 2.0f, 4.0f, 4.0f);
            }
        }
        else
        {
        waveStroke = {};
        for (int i = 0; i < n; ++i)
            top.lineTo (a.getX() + a.getWidth() * (float) i / (float) juce::jmax (1, n - 1), mid - dp.maxs[(size_t) i] * waveScale * h);
        for (int i = n - 1; i >= 0; --i)
            top.lineTo (a.getX() + a.getWidth() * (float) i / (float) juce::jmax (1, n - 1), mid - dp.mins[(size_t) i] * waveScale * h);
        top.closeSubPath();
        waveCache = top;
        }
    }

    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<float> (xs, a.getY(), xe - xs, a.getHeight()).toNearestInt());
        juce::ColourGradient grad (accent2, 0.0f, a.getY(), accent2, 0.0f, a.getBottom(), false);
        grad.addColour (0.5, recording ? recRed : accent);
        g.setGradientFill (grad);
        g.fillPath (waveCache);
    }
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.excludeClipRegion (juce::Rectangle<float> (xs, a.getY() - 30.0f, xe - xs, a.getHeight() + 60.0f).toNearestInt());
        g.setColour (waveDim);
        g.fillPath (waveCache);
    }

    if (! waveStroke.isEmpty() && ! recording)
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<float> (xs, a.getY(), xe - xs, a.getHeight()).toNearestInt());
        g.setColour (accent2);
        g.strokePath (waveStroke, juce::PathStrokeType (1.6f));
    }

    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine ((int) mid, a.getX(), a.getRight());

    if (recording)
    {
        g.setColour (recRed);
        g.fillEllipse (a.getRight() - 16.0f, a.getY() + 4.0f, 8.0f, 8.0f);
        return;
    }

    // Uebersichtsleiste: nur beim Zoomen
    if (zoomed())
    {
        const float by = (float) getHeight() - 7.0f;
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRoundedRectangle (a.getX(), by, a.getWidth(), 4.0f, 2.0f);
        g.setColour (accent.withAlpha (0.85f));
        g.fillRoundedRectangle (a.getX() + a.getWidth() * viewStart, by, juce::jmax (6.0f, a.getWidth() * viewSpan), 4.0f, 2.0f);
    }
    g.reduceClipRegion (getLocalBounds().reduced (8, 0));

    // Marker
    auto drawMarker = [&] (float x, bool isStart)
    {
        g.setColour (text);
        g.fillRect (x - 1.0f, a.getY() - 6.0f, 2.0f, a.getHeight() + 6.0f);
        juce::Path flag;
        const float fy = a.getBottom() - 16.0f;
        if (isStart) flag.addRoundedRectangle (x, fy, 12.0f, 16.0f, 3.0f, 3.0f, false, true, false, true);
        else         flag.addRoundedRectangle (x - 12.0f, fy, 12.0f, 16.0f, 3.0f, 3.0f, true, false, true, false);
        g.fillPath (flag);
        g.setColour (inset);
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.drawText (isStart ? "S" : "E", juce::Rectangle<float> (isStart ? x : x - 12.0f, fy, 12.0f, 16.0f),
                    juce::Justification::centred);
    };
    // Slices: gewaehlter Slice gefuellt, aktive Marker mit Dreieck, ausgeschaltete (Hide) nur als Umriss
    if (processor.isSliceOn() && pk.numSourceSamples > 0)
    {
        const auto bounds = processor.getSliceBounds();
        const int firstKey = processor.getSliceFirstKey();
        const int num = (int) bounds.size() - 1;
        const int sel = processor.getSelectedSlice();
        const float total = (float) pk.numSourceSamples;
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        for (int i = 0; i < num; ++i)
        {
            const float x = xForFrac ((float) bounds[(size_t) i] / total);
            const float xNext = xForFrac ((float) bounds[(size_t) i + 1] / total);
            if (i == sel)
            {
                g.setColour (delayCol.withAlpha (0.20f));
                g.fillRect (x, a.getY(), xNext - x, a.getHeight());
            }
            g.setColour (delayCol.withAlpha (0.85f));
            g.fillRect (x - 0.5f, a.getY(), 1.0f, a.getHeight());
            if (xNext - x > 16.0f)
            {
                g.setColour (i == sel ? text : delayCol);
                g.drawText (PitchDetector::noteName (firstKey + i), juce::Rectangle<float> (x + 3.0f, a.getY() + 12.0f, xNext - x - 4.0f, 12.0f),
                            juce::Justification::centredLeft, false);
            }
        }
        for (const auto& m : processor.getSliceMarkers())
        {
            const float x = xForFrac ((float) m.pos / total);
            juce::Path tri;
            tri.addTriangle (x - 5.0f, a.getY(), x + 5.0f, a.getY(), x, a.getY() + 9.0f);
            if (m.hidden)
            {
                g.setColour (delayCol.withAlpha (0.45f));
                g.fillRect (x - 0.5f, a.getY(), 1.0f, a.getHeight());
                g.strokePath (tri, juce::PathStrokeType (1.0f));
            }
            else
            {
                g.setColour (delayCol);
                g.fillPath (tri);
            }
        }
    }

    drawMarker (xs, true);
    drawMarker (xe, false);

    // Laenge des Ausschnitts
    if (totalSec > 0.0)
    {
        const double region = (double) (endFrac() - startFrac()) * totalSec;
        g.setColour (text);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (region, 2) + " s", juce::Rectangle<float> ((xs + xe) * 0.5f - 40.0f, a.getBottom() - 18.0f, 80.0f, 14.0f),
                    juce::Justification::centred);
    }

    // Playhead
    const float pp = processor.getPlayPosition();
    if (pp >= 0.0f)
    {
        const float x = xForFrac (pp);
        g.setColour (juce::Colours::white.withAlpha (0.15f));
        g.fillRect (x - 3.0f, a.getY(), 6.0f, a.getHeight());
        g.setColour (juce::Colours::white);
        g.fillRect (x - 0.75f, a.getY(), 1.5f, a.getHeight());
    }
}

void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    if (zoomed() && e.y >= getHeight() - 9)
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        return;
    }
    setMouseCursor (hitTestMarker ((float) e.x) != Drag::none ? juce::MouseCursor::LeftRightResizeCursor
                                                               : juce::MouseCursor::NormalCursor);
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    if (recording || peaks.isEmpty())
        return;

    if (zoomed() && e.y >= getHeight() - 9)
    {
        // Uebersichtsleiste: Ausschnitt verschieben
        auto a = waveArea();
        const float f = ((float) e.x - a.getX()) / juce::jmax (1.0f, a.getWidth());
        const bool inThumb = f >= viewStart && f <= viewStart + viewSpan;
        grabOffset = inThumb ? f - viewStart : viewSpan * 0.5f;
        dragging = Drag::scroll;
        setView (f - grabOffset, viewSpan);
        return;
    }
    dragging = hitTestMarker ((float) e.x);
    if (dragging == Drag::none && processor.isSliceOn())
    {
        // Slice-Mode: Dreieck anklicken = Marker aus / an, Slice anklicken = waehlen und anspielen
        const float x = (float) e.x;
        const float total = (float) juce::jmax (1, peaks.numSourceSamples);
        if (e.y < (int) waveArea().getY() + 14)
        {
            for (const auto& m : processor.getSliceMarkers())
                if (std::abs (xForFrac ((float) m.pos / total) - x) <= 7.0f)
                {
                    processor.toggleSliceMarker (m.pos);
                    return;
                }
        }
        if (x < xForFrac (startFrac()) || x > xForFrac (endFrac()))
        {
            processor.selectSlice (-1);
            return;
        }
        const auto bounds = processor.getSliceBounds();
        const int pos = (int) (fracForX (x) * total);
        for (int i = 0; i + 1 < (int) bounds.size(); ++i)
            if (pos >= bounds[(size_t) i] && pos < bounds[(size_t) i + 1])
            {
                processor.selectSlice (i);
                processor.previewSlice (i);
                return;
            }
        return;
    }
    if (dragging == Drag::none)
    {
        const float x = (float) e.x;
        dragging = std::abs (x - xForFrac (startFrac())) < std::abs (x - xForFrac (endFrac())) ? Drag::start : Drag::end;
    }
    if (dragging == Drag::start)
        processor.apvts.getParameter (ParamIDs::start)->beginChangeGesture();
    processor.apvts.getParameter (ParamIDs::length)->beginChangeGesture();
    mouseDrag (e);
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging == Drag::none)
        return;

    if (dragging == Drag::scroll)
    {
        auto a = waveArea();
        setView (((float) e.x - a.getX()) / juce::jmax (1.0f, a.getWidth()) - grabOffset, viewSpan);
        return;
    }

    float f = fracForX ((float) e.x);
    if (! e.mods.isShiftDown() && peaks.numSourceSamples > 0)
    {
        // Auf den naechsten Nulldurchgang einrasten (Shift = frei), damit es nicht klickt
        const float total = (float) peaks.numSourceSamples;
        const double sr = juce::jmax (1.0, peaks.sampleRate);
        const float pixelSamples = viewSpan * total / juce::jmax (1.0f, waveArea().getWidth());
        const int radius = (int) juce::jlimit (sr * 0.005, sr * 0.02, (double) pixelSamples * 1.5);
        f = (float) processor.snapToZeroCrossing ((int) (f * total), radius) / total;
    }
    const float end = endFrac();

    if (dragging == Drag::start)
    {
        const float newStart = juce::jlimit (0.0f, end - 0.001f, f);
        setParam (ParamIDs::start, newStart);
        setParam (ParamIDs::length, juce::jlimit (0.001f, 1.0f, (end - newStart) / juce::jmax (0.0001f, 1.0f - newStart)));
    }
    else
    {
        const float s = startFrac();
        const float newEnd = juce::jmax (f, s + 0.001f);
        setParam (ParamIDs::length, juce::jlimit (0.001f, 1.0f, (newEnd - s) / juce::jmax (0.0001f, 1.0f - s)));
    }
    repaint();
}

void WaveformView::mouseUp (const juce::MouseEvent&)
{
    if (dragging == Drag::none)
        return;
    if (dragging == Drag::scroll)
    {
        dragging = Drag::none;
        return;
    }
    if (dragging == Drag::start)
        processor.apvts.getParameter (ParamIDs::start)->endChangeGesture();
    processor.apvts.getParameter (ParamIDs::length)->endChangeGesture();
    dragging = Drag::none;
    if (onTrimChanged)
        onTrimChanged();
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (recording)
        return;
    if (zoomed() && ! e.mods.isAltDown())
    {
        setView (0.0f, 1.0f);   // Zoom zuruecksetzen; Alt + Doppelklick setzt den Trim zurueck
        return;
    }
    if (processor.isSliceOn())
        return;
    setParam (ParamIDs::start, 0.0f);
    setParam (ParamIDs::length, 1.0f);
    repaint();
    if (onTrimChanged)
        onTrimChanged();
}
