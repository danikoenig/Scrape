#include "BrowserPanel.h"
#include "PageCapture.h"
#include "Look.h"


namespace
{
    struct Site { const char* name; const char* url; };
    // Alphabetisch sortiert (ohne Gross-/Kleinschreibung)
    const Site siteList[] = {
        { "Bandcamp",             "https://bandcamp.com" },
        { "BBC Sound Effects",    "https://sound-effects.bbcrewind.co.uk" },
        { "Freesound",            "https://freesound.org" },
        { "Internet Archive",     "https://archive.org/details/movies" },
        { "Looperman",            "https://www.looperman.com" },
        { "Mixcloud",             "https://www.mixcloud.com" },
        { "myNoise",              "https://mynoise.net" },
        { "NTS Radio",            "https://www.nts.live" },
        { "Pixabay Sound Effects","https://pixabay.com/sound-effects/" },
        { "Radio Garden",         "https://radio.garden" },
        { "SoundCloud",           "https://soundcloud.com" },
        { "TuneIn (world radio)", "https://tunein.com" },
        { "Vimeo",                "https://vimeo.com" },
        { "Wikimedia Audio",      "https://commons.wikimedia.org/wiki/Category:Audio_files" },
        { "Xeno-canto (birds)",   "https://xeno-canto.org" },
        { "YouTube",              "https://www.youtube.com" },
        { "Zapsplat",             "https://www.zapsplat.com" }
    };

    const char* userAgent = "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 "
                            "(KHTML, like Gecko) Version/17.5 Safari/605.1.15";
}

//==============================================================================
class BrowserPanel::View : public juce::WebBrowserComponent
{
public:
    View (const Options& o, BrowserPanel& p) : juce::WebBrowserComponent (o), owner (p) {}

    bool pageAboutToLoad (const juce::String& url) override
    {
        owner.urlChanged (url);
        return true;
    }
    void pageFinishedLoading (const juce::String& url) override { owner.urlChanged (url); }
    void newWindowAttemptingToLoad (const juce::String& url) override { goToURL (url); }

private:
    BrowserPanel& owner;
};

//==============================================================================
BrowserPanel::BrowserPanel (ScrapeProcessor& p) : processor (p)
{
    using Options = juce::WebBrowserComponent::Options;
    auto options = Options()
                       .withNativeIntegrationEnabled()
                       .withKeepPageLoadedWhenBrowserIsHidden()
                       .withUserAgent (userAgent)
                       .withUserScript (PageCapture::script())
                       .withEventListener ("scrapeAudio",  [this] (const juce::var& v) { onAudioEvent (v); })
                       .withEventListener ("scrapeStatus", [this] (const juce::var& v) { onStatusEvent (v); });

    view = std::make_unique<View> (options, *this);
    addAndMakeVisible (*view);

    for (auto* b : { &backButton, &forwardButton, &reloadButton })
        addAndMakeVisible (b);
    backButton.setTooltip ("Back");
    forwardButton.setTooltip ("Forward");
    reloadButton.setTooltip ("Reload");
    backButton.onClick = [this] { view->goBack(); };
    forwardButton.onClick = [this] { view->goForward(); };
    reloadButton.onClick = [this] { view->refresh(); };

    address.setMultiLine (false);
    address.setReturnKeyStartsNewLine (false);
    address.setIndents (10, 6);
    address.setSelectAllWhenFocused (true);
    address.onReturnKey = [this] { goTo (address.getText()); view->grabKeyboardFocus(); };
    addAndMakeVisible (address);

    sites.setTextWhenNothingSelected ("Sites");
    int id = 1;
    for (auto& s : siteList)
        sites.addItem (s.name, id++);
    sites.onChange = [this]
    {
        const int idx = sites.getSelectedId() - 1;
        if (idx >= 0 && idx < (int) std::size (siteList))
            goTo (siteList[idx].url);
    };
    addAndMakeVisible (sites);

    goTo (processor.lastUrl.isNotEmpty() ? processor.lastUrl : juce::String ("https://freesound.org"));
}

BrowserPanel::~BrowserPanel() = default;

void BrowserPanel::lookAndFeelChanged()
{
    SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
    address.setColour (juce::TextEditor::backgroundColourId, inset);
    address.setColour (juce::TextEditor::textColourId, text);
    address.setColour (juce::TextEditor::outlineColourId, cardBorder);
    address.setColour (juce::TextEditor::focusedOutlineColourId, accent);
    address.setTextToShowWhenEmpty ("Search or enter a web address", textDim);
    address.setFont (F (13.0f));
    address.applyColourToAllText (text);
}

void BrowserPanel::paint (juce::Graphics& g)
{
    SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
    g.setColour (inset);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
}

void BrowserPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    auto bar = r.removeFromTop (28);
    backButton.setBounds (bar.removeFromLeft (30));
    bar.removeFromLeft (4);
    forwardButton.setBounds (bar.removeFromLeft (30));
    bar.removeFromLeft (4);
    reloadButton.setBounds (bar.removeFromLeft (30));
    bar.removeFromLeft (8);
    sites.setBounds (bar.removeFromRight (130));
    bar.removeFromRight (8);
    address.setBounds (bar);
    r.removeFromTop (6);
    view->setBounds (r);
}

void BrowserPanel::goTo (const juce::String& input)
{
    auto t = input.trim();
    if (t.isEmpty())
        return;

    juce::String url = t;
    if (! (t.startsWithIgnoreCase ("http://") || t.startsWithIgnoreCase ("https://")))
    {
        if (t.containsChar (' ') || ! t.containsChar ('.'))
            url = "https://duckduckgo.com/?q=" + juce::URL::addEscapeChars (t, true);
        else
            url = "https://" + t;
    }

    view->goToURL (url);
}

void BrowserPanel::urlChanged (const juce::String& url)
{
    currentUrl = url;
    processor.lastUrl = url;
    if (! address.hasKeyboardFocus (true))
        address.setText (url, false);
}

void BrowserPanel::armPage (bool on)
{
    if (view != nullptr)
        view->evaluateJavascript (juce::String ("window.__scrape && window.__scrape.arm(") + (on ? "true" : "false") + ");");
}

void BrowserPanel::pauseMedia()
{
    if (view != nullptr)
        view->evaluateJavascript ("document.querySelectorAll('video,audio').forEach(function(m){try{m.pause();}catch(e){}});");
}

void BrowserPanel::onAudioEvent (const juce::var& v)
{
    if (! processor.isRecording() || processor.getCaptureSource() != CaptureSource::page)
        return;

    std::vector<float> l, r;
    double sr = 0.0;
    if (PageCapture::decode (v, l, r, sr))
        processor.getRecorder().push (l.data(), r.data(), (int) l.size(), sr);
}

void BrowserPanel::onStatusEvent (const juce::var& v)
{
    if (v.isObject())
        processor.setPageStatus (v.getProperty ("msg", juce::var()).toString());
}
