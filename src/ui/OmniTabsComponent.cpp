#include "ui/OmniTabsComponent.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace omnitube::ui
{
namespace
{
juce::String guessMimeType(const juce::String& path)
{
    const auto lower = path.toLowerCase();
    if (lower.endsWith(".html")) return "text/html; charset=utf-8";
    if (lower.endsWith(".css"))  return "text/css; charset=utf-8";
    if (lower.endsWith(".js") || lower.endsWith(".mjs")) return "application/javascript; charset=utf-8";
    if (lower.endsWith(".json")) return "application/json; charset=utf-8";
    if (lower.endsWith(".woff2")) return "font/woff2";
    if (lower.endsWith(".woff"))  return "font/woff";
    if (lower.endsWith(".otf"))   return "font/otf";
    if (lower.endsWith(".svg"))   return "image/svg+xml";
    if (lower.endsWith(".sf2") || lower.endsWith(".sf3")) return "application/octet-stream";
    if (lower.endsWith(".musicxml") || lower.endsWith(".xml")) return "application/xml; charset=utf-8";
    return "application/octet-stream";
}

juce::String formatTimeMs(double ms)
{
    const int totalSec = std::max(0, static_cast<int>(std::floor(ms / 1000.0)));
    const int mins = totalSec / 60;
    const int secs = totalSec % 60;
    std::ostringstream oss;
    oss << std::setw(2) << std::setfill('0') << mins << ":"
        << std::setw(2) << std::setfill('0') << secs;
    return juce::String(oss.str());
}

juce::String jsQuoted(const juce::String& raw)
{
    return juce::JSON::toString(juce::var(raw));
}
} // namespace

// ---------------------------------------------------------------------------
// Per-track mixer row widget (accessible by mouse & keyboard, non-color-only state)
// ---------------------------------------------------------------------------
class OmniTabsComponent::TrackMixerRow final : public juce::Component
{
public:
    TrackMixerRow(const omnitabs::TrackMixState& initial, bool effectivelyAudible)
        : trackIndex(initial.trackIndex),
          audible(effectivelyAudible)
    {
        nameLabel.setText(initial.name, juce::dontSendNotification);
        nameLabel.setFont(ds::uiFont(12.0f, true));
        nameLabel.setColour(juce::Label::textColourId, audible ? ds::color::kTextPrimary : ds::color::kTextMuted);
        addAndMakeVisible(nameLabel);

        const auto badge = initial.instrumentName + " | Ch " + juce::String(initial.primaryChannel + 1)
                         + (audible ? "" : " [SILENCIADA]");
        instLabel.setText(badge, juce::dontSendNotification);
        instLabel.setFont(ds::monoFont(10.0f));
        instLabel.setColour(juce::Label::textColourId, ds::color::kTextMuted);
        addAndMakeVisible(instLabel);

        viewBtn.setButtonText("Ver");
        viewBtn.setTooltip(juce::String::fromUTF8("Mostrar esta pista en la tablatura (independiente de Mute/Solo)"));
        viewBtn.onClick = [this] { if (onViewClicked) onViewClicked(trackIndex); };
        addAndMakeVisible(viewBtn);

        muteBtn.setButtonText(initial.muted ? "[M]" : "M");
        muteBtn.setClickingTogglesState(true);
        muteBtn.setToggleState(initial.muted, juce::dontSendNotification);
        muteBtn.setTooltip(juce::String::fromUTF8("Silenciar esta pista (Mute prevalece sobre Solo)"));
        muteBtn.setColour(juce::TextButton::buttonOnColourId, ds::color::kErrorRed.darker(0.25f));
        muteBtn.onClick = [this]
        {
            const bool m = muteBtn.getToggleState();
            muteBtn.setButtonText(m ? "[M]" : "M");
            if (onMuteToggled) onMuteToggled(trackIndex, m);
        };
        addAndMakeVisible(muteBtn);

        soloBtn.setButtonText(initial.solo ? "[S]" : "S");
        soloBtn.setClickingTogglesState(true);
        soloBtn.setToggleState(initial.solo, juce::dontSendNotification);
        soloBtn.setTooltip(juce::String::fromUTF8("Escuchar en Solo (admite múltiples pistas en Solo)"));
        soloBtn.setColour(juce::TextButton::buttonOnColourId, ds::color::kAccentCopper.darker(0.15f));
        soloBtn.onClick = [this]
        {
            const bool s = soloBtn.getToggleState();
            soloBtn.setButtonText(s ? "[S]" : "S");
            if (onSoloToggled) onSoloToggled(trackIndex, s);
        };
        addAndMakeVisible(soloBtn);

        volSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        volSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 18);
        volSlider.setRange(0.0, 150.0, 1.0);
        volSlider.setTextValueSuffix("%");
        volSlider.setValue(std::round(initial.volume * 100.0), juce::dontSendNotification);
        volSlider.setWantsKeyboardFocus(true);
        volSlider.setTooltip(juce::String::fromUTF8("Volumen de la pista (0% - 150%, accesible por teclado)"));
        volSlider.onValueChange = [this]
        {
            if (onVolumeChanged) onVolumeChanged(trackIndex, volSlider.getValue() / 100.0);
        };
        addAndMakeVisible(volSlider);
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().reduced(1);
        g.setColour(ds::color::kBgPanel);
        g.fillRoundedRectangle(b.toFloat(), 3.0f);
        g.setColour(audible ? ds::color::kBorderSubtle : ds::color::kErrorRed.withAlpha(0.35f));
        g.drawRoundedRectangle(b.toFloat(), 3.0f, 1.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(6, 4);
        auto top = r.removeFromTop(20);
        soloBtn.setBounds(top.removeFromRight(32));
        top.removeFromRight(3);
        muteBtn.setBounds(top.removeFromRight(32));
        top.removeFromRight(3);
        viewBtn.setBounds(top.removeFromRight(34));
        top.removeFromRight(4);
        nameLabel.setBounds(top);

        instLabel.setBounds(r.removeFromTop(14));
        r.removeFromTop(2);
        volSlider.setBounds(r);
    }

    std::function<void(int)> onViewClicked;
    std::function<void(int, bool)> onMuteToggled;
    std::function<void(int, bool)> onSoloToggled;
    std::function<void(int, double)> onVolumeChanged;

private:
    int trackIndex = 0;
    bool audible = true;
    juce::Label nameLabel;
    juce::Label instLabel;
    juce::TextButton viewBtn;
    juce::TextButton muteBtn;
    juce::TextButton soloBtn;
    juce::Slider volSlider;
};

// ---------------------------------------------------------------------------
// Non-modal Songsterr Search Window (own HWND floats cleanly above WebView2)
// ---------------------------------------------------------------------------
class OmniTabsComponent::SongsterrSearchWindow final : public juce::DocumentWindow
{
public:
    class Content final : public juce::Component, private juce::ListBoxModel
    {
    public:
        Content()
        {
            headerLabel.setText(juce::String::fromUTF8("BUSCAR E IMPORTAR DESDE SONGSTERR"), juce::dontSendNotification);
            headerLabel.setFont(ds::monoFont(12.0f, true));
            headerLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
            addAndMakeVisible(headerLabel);

            queryBox.setTextToShowWhenEmpty(
                juce::String::fromUTF8("Artista, canción, URL de Songsterr o ID numérico..."),
                ds::color::kTextMuted);
            queryBox.onTextChange = [this] { updateDirectImportButton(); };
            queryBox.onReturnKey = [this]
            {
                const auto q = queryBox.getText().trim();
                if (q.isNotEmpty() && onSearchRequested)
                    onSearchRequested(q);
            };
            addAndMakeVisible(queryBox);

            searchBtn.setButtonText("Buscar");
            searchBtn.onClick = [this]
            {
                if (onSearchRequested && queryBox.getText().trim().isNotEmpty())
                    onSearchRequested(queryBox.getText().trim());
            };
            addAndMakeVisible(searchBtn);

            directImportBtn.setButtonText("Importar ID");
            directImportBtn.setTooltip(juce::String::fromUTF8("Importa directamente la URL o el ID numérico pegado en la barra"));
            directImportBtn.setEnabled(false);
            directImportBtn.onClick = [this]
            {
                if (isBusy)
                    return;
                if (const auto id = omnitabs::SongsterrClient::extractSongIdFromInput(queryBox.getText().trim().toStdString()))
                {
                    if (onImportRequested)
                        onImportRequested(*id, false, -1);
                }
            };
            addAndMakeVisible(directImportBtn);

            cancelBtn.setButtonText("Cancelar");
            cancelBtn.setEnabled(false);
            cancelBtn.onClick = [this]
            {
                if (onCancelRequested)
                    onCancelRequested();
            };
            addAndMakeVisible(cancelBtn);

            guitarOnlyToggle.setButtonText("Solo con guitarra");
            guitarOnlyToggle.setToggleState(false, juce::dontSendNotification);
            guitarOnlyToggle.onClick = [this] { applyResultsFilter(); };
            addAndMakeVisible(guitarOnlyToggle);

            resultsList.setModel(this);
            resultsList.setRowHeight(50);
            resultsList.setColour(juce::ListBox::backgroundColourId, ds::color::kBgPanel);
            resultsList.setColour(juce::ListBox::outlineColourId, ds::color::kBorderSubtle);
            resultsList.setOutlineThickness(1);
            addAndMakeVisible(resultsList);

            trackPickLabel.setText("Pista inicial:", juce::dontSendNotification);
            trackPickLabel.setFont(ds::monoFont(11.0f, true));
            trackPickLabel.setColour(juce::Label::textColourId, ds::color::kTextSecondary);
            addAndMakeVisible(trackPickLabel);

            trackPickBox.setTextWhenNothingSelected(juce::String::fromUTF8("Automática (mejor guitarra)"));
            trackPickBox.setEnabled(false);
            addAndMakeVisible(trackPickBox);

            importBtn.setButtonText("Importar y abrir");
            importBtn.setEnabled(false);
            importBtn.onClick = [this] { triggerSelectedImport(false); };
            addAndMakeVisible(importBtn);

            refreshBtn.setButtonText("Re-descargar");
            refreshBtn.setTooltip(juce::String::fromUTF8("Fuerza descarga nueva aunque ya exista en tu biblioteca"));
            refreshBtn.setEnabled(false);
            refreshBtn.onClick = [this] { triggerSelectedImport(true); };
            addAndMakeVisible(refreshBtn);

            openBrowserBtn.setButtonText("Abrir en navegador");
            openBrowserBtn.onClick = [this]
            {
                const int row = resultsList.getSelectedRow();
                if (row >= 0 && row < static_cast<int>(results.size()))
                {
                    juce::URL(omnitabs::SongsterrClient::buildFallbackUrl(results[static_cast<size_t>(row)].songId))
                        .launchInDefaultBrowser();
                }
                else if (lastFallbackUrl.isNotEmpty())
                {
                    juce::URL(lastFallbackUrl).launchInDefaultBrowser();
                }
                else
                {
                    const auto q = queryBox.getText().trim();
                    const auto links = omnitabs::TabSearchProviders::buildAuthorizedExternalLinks(q);
                    if (!links.empty())
                        juce::URL(links[0].url).launchInDefaultBrowser();
                }
            };
            addAndMakeVisible(openBrowserBtn);

            statusLabel.setText(juce::String::fromUTF8("Escribe una búsqueda, pega una URL de Songsterr o un songId."),
                                juce::dontSendNotification);
            statusLabel.setFont(ds::uiFont(11.5f));
            statusLabel.setColour(juce::Label::textColourId, ds::color::kTextPrimary);
            addAndMakeVisible(statusLabel);

            noticeLabel.setText(
                juce::String::fromUTF8("Proveedor comunitario opcional; si Songsterr bloquea o devuelve ERR_ACCESS_POLICY, usa 'Abrir en navegador'."),
                juce::dontSendNotification);
            noticeLabel.setFont(ds::uiFont(10.5f));
            noticeLabel.setColour(juce::Label::textColourId, ds::color::kTextMuted);
            addAndMakeVisible(noticeLabel);
        }

        void setQueryText(const juce::String& q)
        {
            if (q.trim().isNotEmpty())
                queryBox.setText(q.trim(), juce::dontSendNotification);
            updateDirectImportButton();
        }

        void setBusy(bool busy, const juce::String& msg)
        {
            isBusy = busy;
            searchBtn.setEnabled(!busy);
            cancelBtn.setEnabled(busy);
            updateDirectImportButton();
            updateActionButtons();
            if (msg.isNotEmpty())
                statusLabel.setText(msg, juce::dontSendNotification);
        }

        void setStatus(const juce::String& msg, const juce::String& fallbackUrl = {})
        {
            statusLabel.setText(msg, juce::dontSendNotification);
            if (fallbackUrl.isNotEmpty())
                lastFallbackUrl = fallbackUrl;
        }

        void setResults(std::vector<omnitabs::SongsterrSearchResult> newResults)
        {
            allResults = std::move(newResults);
            applyResultsFilter();
        }

        void refreshCacheBadges()
        {
            resultsList.repaint();
            updateActionButtons();
        }

        void paint(juce::Graphics& g) override
        {
            g.fillAll(ds::color::kBgMain);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced(12);
            auto hdrRow = r.removeFromTop(22);
            guitarOnlyToggle.setBounds(hdrRow.removeFromRight(142));
            headerLabel.setBounds(hdrRow);
            r.removeFromTop(6);

            auto searchRow = r.removeFromTop(28);
            cancelBtn.setBounds(searchRow.removeFromRight(76));
            searchRow.removeFromRight(6);
            directImportBtn.setBounds(searchRow.removeFromRight(92));
            searchRow.removeFromRight(6);
            searchBtn.setBounds(searchRow.removeFromRight(72));
            searchRow.removeFromRight(6);
            queryBox.setBounds(searchRow);
            r.removeFromTop(8);

            noticeLabel.setBounds(r.removeFromBottom(18));
            r.removeFromBottom(4);
            statusLabel.setBounds(r.removeFromBottom(20));
            r.removeFromBottom(8);

            auto btnRow = r.removeFromBottom(28);
            importBtn.setBounds(btnRow.removeFromLeft(168));
            btnRow.removeFromLeft(8);
            refreshBtn.setBounds(btnRow.removeFromLeft(112));
            btnRow.removeFromLeft(8);
            openBrowserBtn.setBounds(btnRow.removeFromLeft(142));
            r.removeFromBottom(8);

            auto trackRow = r.removeFromBottom(26);
            trackPickLabel.setBounds(trackRow.removeFromLeft(94));
            trackPickBox.setBounds(trackRow);
            r.removeFromBottom(8);

            resultsList.setBounds(r);
        }

        std::function<void(const juce::String&)> onSearchRequested;
        std::function<void(int64_t, bool, int)> onImportRequested;
        std::function<void()> onCancelRequested;
        std::function<bool(int64_t)> isSongCachedFn;

    private:
        static bool songHasGuitarTrack(const omnitabs::SongsterrSearchResult& item)
        {
            for (const auto& t : item.tracks)
            {
                if (t.isPercussion)
                    continue;
                const auto li = t.instrument.toLowerCase();
                const auto ln = t.name.toLowerCase();
                const bool isBass = (t.instrumentId >= 32 && t.instrumentId <= 39)
                                 || li.contains("bass") || ln.contains("bass");
                if (!isBass && ((t.instrumentId >= 24 && t.instrumentId <= 31)
                                || li.contains("guitar") || ln.contains("guitar")
                                || t.tuning.size() >= 6))
                {
                    return true;
                }
            }
            return false;
        }

        void updateDirectImportButton()
        {
            const bool hasId = omnitabs::SongsterrClient::extractSongIdFromInput(
                queryBox.getText().trim().toStdString()).has_value();
            directImportBtn.setEnabled(!isBusy && hasId);
        }

        void applyResultsFilter()
        {
            const bool onlyGuitar = guitarOnlyToggle.getToggleState();
            results.clear();
            results.reserve(allResults.size());
            for (const auto& item : allResults)
            {
                if (!onlyGuitar || songHasGuitarTrack(item))
                    results.push_back(item);
            }
            resultsList.updateContent();
            if (!results.empty())
                resultsList.selectRow(0);
            else
                refreshTrackPickerForSelectedRow();
            resultsList.repaint();
            updateActionButtons();
        }

        void refreshTrackPickerForSelectedRow()
        {
            trackPickBox.clear(juce::dontSendNotification);
            const int row = resultsList.getSelectedRow();
            if (row < 0 || row >= static_cast<int>(results.size()))
            {
                trackPickBox.setEnabled(false);
                return;
            }

            const auto& item = results[static_cast<size_t>(row)];
            if (item.tracks.empty())
            {
                trackPickBox.addItem(juce::String::fromUTF8("Pista predeterminada"), 1);
                trackPickBox.setSelectedId(1, juce::dontSendNotification);
                trackPickBox.setEnabled(false);
                return;
            }

            for (size_t i = 0; i < item.tracks.size(); ++i)
            {
                const auto& t = item.tracks[i];
                juce::String lbl = juce::String(static_cast<int>(i) + 1) + ". " + t.name;
                if (t.instrument.isNotEmpty() && !t.name.containsIgnoreCase(t.instrument))
                    lbl += " (" + t.instrument + ")";
                const auto tuningLbl = omnitabs::SongsterrClient::formatTuningLabel(t.tuning);
                if (tuningLbl.isNotEmpty())
                    lbl += juce::String::fromUTF8(" — ") + tuningLbl;
                trackPickBox.addItem(lbl, static_cast<int>(i) + 1);
            }

            const int bestIdx = omnitabs::SongsterrClient::pickBestGuitarTrackIndex(item.tracks, item.defaultTrack);
            trackPickBox.setSelectedId(bestIdx + 1, juce::dontSendNotification);
            trackPickBox.setEnabled(true);
        }

        void triggerSelectedImport(bool forceRefresh)
        {
            if (isBusy)
                return;
            const int row = resultsList.getSelectedRow();
            if (row >= 0 && row < static_cast<int>(results.size()) && onImportRequested)
            {
                const int chosenTrack = trackPickBox.isEnabled() ? (trackPickBox.getSelectedId() - 1) : -1;
                onImportRequested(results[static_cast<size_t>(row)].songId, forceRefresh, chosenTrack);
            }
        }

        void updateActionButtons()
        {
            const int row = resultsList.getSelectedRow();
            const bool valid = (row >= 0 && row < static_cast<int>(results.size()));
            const bool cached = valid && isSongCachedFn && isSongCachedFn(results[static_cast<size_t>(row)].songId);
            importBtn.setButtonText(cached ? "Abrir desde biblioteca" : "Importar y abrir");
            importBtn.setEnabled(!isBusy && valid);
            refreshBtn.setEnabled(!isBusy && valid && cached);
            trackPickBox.setEnabled(!isBusy && valid && !results[static_cast<size_t>(row)].tracks.empty());
        }

        int getNumRows() override { return static_cast<int>(results.size()); }

        void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override
        {
            if (rowNumber < 0 || rowNumber >= static_cast<int>(results.size()))
                return;

            const auto& item = results[static_cast<size_t>(rowNumber)];
            const bool cached = isSongCachedFn && isSongCachedFn(item.songId);

            if (rowIsSelected)
            {
                g.setColour(ds::color::kSelection);
                g.fillRect(0, 0, width, height);
            }

            auto area = juce::Rectangle<int>(0, 0, width, height).reduced(8, 5);
            auto top = area.removeFromTop(20);

            if (cached || !item.hasPlayer)
            {
                const juce::String badge = cached ? "[En biblioteca]" : "[Sin tab interactiva]";
                auto badgeArea = top.removeFromRight(125);
                g.setColour(cached ? ds::color::kAccentCopper : ds::color::kWarnAmber);
                g.setFont(ds::monoFont(10.0f, true));
                g.drawText(badge, badgeArea, juce::Justification::centredRight, true);
            }

            g.setColour(ds::color::kTextPrimary);
            g.setFont(ds::uiFont(13.0f, true));
            const auto titleLine = (item.artist.isNotEmpty() ? (item.artist + juce::String::fromUTF8(" — ")) : juce::String())
                                   + item.title;
            g.drawText(titleLine, top, juce::Justification::centredLeft, true);

            const juce::String meta = omnitabs::SongsterrClient::formatTrackSummaryLine(item.tracks)
                                    + "  |  ID " + juce::String(item.songId);

            g.setColour(ds::color::kTextMuted);
            g.setFont(ds::monoFont(10.5f));
            g.drawText(meta, area, juce::Justification::centredLeft, true);
        }

        void selectedRowsChanged(int) override
        {
            refreshTrackPickerForSelectedRow();
            updateActionButtons();
        }

        void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override
        {
            if (row >= 0 && row < static_cast<int>(results.size()))
                triggerSelectedImport(false);
        }

        bool isBusy = false;
        juce::String lastFallbackUrl;
        std::vector<omnitabs::SongsterrSearchResult> allResults;
        std::vector<omnitabs::SongsterrSearchResult> results;

        juce::Label headerLabel;
        juce::ToggleButton guitarOnlyToggle;
        juce::TextEditor queryBox;
        juce::TextButton searchBtn;
        juce::TextButton directImportBtn;
        juce::TextButton cancelBtn;
        juce::ListBox resultsList;
        juce::Label trackPickLabel;
        juce::ComboBox trackPickBox;
        juce::TextButton importBtn;
        juce::TextButton refreshBtn;
        juce::TextButton openBrowserBtn;
        juce::Label statusLabel;
        juce::Label noticeLabel;
    };

    SongsterrSearchWindow()
        : juce::DocumentWindow(juce::String::fromUTF8("OmniTabs — Buscar en Songsterr"),
                               ds::color::kBgMain,
                               juce::DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar(true);
        content = new Content();
        setContentOwned(content, false);
        setResizable(true, false);
        setResizeLimits(520, 380, 960, 760);
        centreWithSize(640, 480);
    }

    Content& getSearchContent() noexcept { return *content; }

    void closeButtonPressed() override
    {
        setVisible(false);
    }

private:
    Content* content = nullptr;
};

// ---------------------------------------------------------------------------
// OmniTabsComponent
// ---------------------------------------------------------------------------
OmniTabsComponent::OmniTabsComponent(const AppPaths& paths,
                                     AudioEngine& engine,
                                     SceneManager& scenes)
    : appPaths(paths),
      audioEngine(engine),
      sceneManager(scenes),
      library(paths),
      soundFontManager(paths, locateOmniTabsAssetsDir())
{
    // Top bar
    searchBox.setTextToShowWhenEmpty(juce::String::fromUTF8("Buscar canción, artista o cola..."), ds::color::kTextMuted);
    searchBox.onTextChange = [this] { refreshLibraryView(); };
    addAndMakeVisible(searchBox);

    loadDemoButton.setButtonText("Demo 2P");
    loadDemoButton.setTooltip(juce::String::fromUTF8("Cargar riff demo original (2 pistas: Lead Guitar + Bass)"));
    loadDemoButton.onClick = [this] { loadDemoFixture(false); };
    addAndMakeVisible(loadDemoButton);

    loadQuartetButton.setButtonText("Demo 4P");
    loadQuartetButton.setTooltip(juce::String::fromUTF8("Cargar cuarteto de prueba de mezclador (4 pistas: Lead + Rhythm + Bass + Drums)"));
    loadQuartetButton.onClick = [this] { loadDemoFixture(true); };
    addAndMakeVisible(loadQuartetButton);

    songsterrSearchButton.setButtonText("+ Songsterr");
    songsterrSearchButton.setTooltip(juce::String::fromUTF8("Buscar e importar tablaturas desde Songsterr (proveedor comunitario opcional)"));
    songsterrSearchButton.setColour(juce::TextButton::buttonColourId, ds::color::kAccentCopper.darker(0.35f));
    songsterrSearchButton.onClick = [this] { openSongsterrSearchWindow(); };
    addAndMakeVisible(songsterrSearchButton);

    trackBox.setTextWhenNothingSelected(juce::String::fromUTF8("Pista visible: —"));
    trackBox.onChange = [this]
    {
        const int idx = trackBox.getSelectedItemIndex();
        if (idx >= 0)
        {
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setTrack(" + juce::String(idx) + ");");
            if (currentSong.has_value())
            {
                currentSong->preferredTrackIndex = idx;
                library.upsertEntry(*currentSong);
            }
        }
    };
    addAndMakeVisible(trackBox);

    layoutToggleButton.setButtonText(juce::String::fromUTF8("Página"));
    layoutToggleButton.setTooltip(juce::String::fromUTF8("Alternar vista Página / Horizontal"));
    layoutToggleButton.onClick = [this]
    {
        isHorizontalLayout = !isHorizontalLayout;
        layoutToggleButton.setButtonText(isHorizontalLayout ? "Horizontal" : juce::String::fromUTF8("Página"));
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setLayout("
               + jsQuoted(isHorizontalLayout ? "horizontal" : "page") + ");");
    };
    addAndMakeVisible(layoutToggleButton);

    themeToggleButton.setButtonText("Oscuro");
    themeToggleButton.setTooltip(juce::String::fromUTF8("Alternar lienzo de partitura Oscuro / Claro"));
    themeToggleButton.onClick = [this]
    {
        isDarkScoreTheme = !isDarkScoreTheme;
        themeToggleButton.setButtonText(isDarkScoreTheme ? "Oscuro" : "Claro");
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setTheme("
               + jsQuoted(isDarkScoreTheme ? "dark" : "light") + ");");
    };
    addAndMakeVisible(themeToggleButton);

    zoomOutButton.setButtonText("-");
    zoomOutButton.onClick = [this]
    {
        currentZoom = std::clamp(currentZoom - 0.1, 0.6, 1.6);
        zoomLabel.setText(juce::String(static_cast<int>(std::round(currentZoom * 100.0))) + "%", juce::dontSendNotification);
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setZoom(" + juce::String(currentZoom, 2) + ");");
    };
    addAndMakeVisible(zoomOutButton);

    zoomLabel.setText("100%", juce::dontSendNotification);
    zoomLabel.setFont(ds::monoFont(11.0f, true));
    zoomLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(zoomLabel);

    zoomInButton.setButtonText("+");
    zoomInButton.onClick = [this]
    {
        currentZoom = std::clamp(currentZoom + 0.1, 0.6, 1.6);
        zoomLabel.setText(juce::String(static_cast<int>(std::round(currentZoom * 100.0))) + "%", juce::dontSendNotification);
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setZoom(" + juce::String(currentZoom, 2) + ");");
    };
    addAndMakeVisible(zoomInButton);

    toggleRightPanelButton.setButtonText("Panel");
    toggleRightPanelButton.setTooltip(juce::String::fromUTF8("Mostrar/ocultar panel derecho (Mezclador / Sonido / Sync)"));
    toggleRightPanelButton.onClick = [this]
    {
        showRightPanel = !showRightPanel;
        resized();
    };
    addAndMakeVisible(toggleRightPanelButton);

    // Left library sidebar + bulk import actions
    libraryHeaderLabel.setText("BIBLIOTECA OMNITABS", juce::dontSendNotification);
    libraryHeaderLabel.setFont(ds::monoFont(11.0f, true));
    libraryHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(libraryHeaderLabel);

    importFilesButton.setButtonText("+ Archivos");
    importFilesButton.setTooltip(juce::String::fromUTF8("Importar uno o varios archivos .gp/.gpx/.gp5/.gp4/.gp3/.musicxml/.xml/.mxl"));
    importFilesButton.onClick = [this] { importScoresViaChooser(); };
    addAndMakeVisible(importFilesButton);

    importFolderButton.setButtonText("Carpeta");
    importFolderButton.setTooltip(juce::String::fromUTF8("Importar carpeta recursivamente (sin bucles symlink, incremental)"));
    importFolderButton.onClick = [this] { importDirectoryViaChooser(omnitabs::BulkImportMode::copyToManagedLibrary); };
    addAndMakeVisible(importFolderButton);

    importZipButton.setButtonText("ZIP");
    importZipButton.setTooltip(juce::String::fromUTF8("Importar colección ZIP de tablaturas (protección Zip Slip / ejecutables)"));
    importZipButton.onClick = [this] { importZipViaChooser(); };
    addAndMakeVisible(importZipButton);

    moreLibraryButton.setButtonText(juce::String::fromUTF8("Más..."));
    moreLibraryButton.setTooltip(juce::String::fromUTF8("Indexar in-place, Manifiestos JSON/CSV, Cola de listas, Carpetas vigiladas y Faltantes"));
    moreLibraryButton.onClick = [this] { showBulkLibraryMoreMenu(); };
    addAndMakeVisible(moreLibraryButton);

    auto setupFilterBtn = [this](juce::TextButton& btn, const juce::String& txt, LibraryFilter f)
    {
        btn.setButtonText(txt);
        btn.setClickingTogglesState(false);
        btn.onClick = [this, f]
        {
            activeLibraryFilter = f;
            refreshLibraryView();
        };
        addAndMakeVisible(btn);
    };
    setupFilterBtn(filterAllBtn, "Todas", LibraryFilter::all);
    setupFilterBtn(filterFavBtn, "Favs", LibraryFilter::favorites);
    setupFilterBtn(filterQueueBtn, "Cola", LibraryFilter::queue);
    setupFilterBtn(filterMissingBtn, "Falt.", LibraryFilter::missing);

    libraryListBox.setModel(this);
    libraryListBox.setRowHeight(44);
    libraryListBox.setColour(juce::ListBox::backgroundColourId, ds::color::kBgPanel);
    libraryListBox.setColour(juce::ListBox::outlineColourId, ds::color::kBorderSubtle);
    libraryListBox.setOutlineThickness(1);
    addAndMakeVisible(libraryListBox);

    favSongButton.setButtonText("Favorita");
    favSongButton.onClick = [this]
    {
        const int row = libraryListBox.getSelectedRow();
        if (activeLibraryFilter != LibraryFilter::queue && row >= 0 && row < static_cast<int>(filteredEntries.size()))
        {
            library.toggleFavorite(filteredEntries[static_cast<size_t>(row)].id);
            refreshLibraryView();
        }
    };
    addAndMakeVisible(favSongButton);

    removeSongButton.setButtonText("Quitar");
    removeSongButton.setTooltip(juce::String::fromUTF8("Quita la entrada del catálogo; el archivo original del usuario nunca se borra."));
    removeSongButton.onClick = [this]
    {
        const int row = libraryListBox.getSelectedRow();
        if (activeLibraryFilter == LibraryFilter::queue)
        {
            if (row >= 0 && row < static_cast<int>(filteredQueueEntries.size()))
            {
                library.removeQueueEntry(filteredQueueEntries[static_cast<size_t>(row)].id);
                refreshLibraryView();
            }
            return;
        }
        if (row >= 0 && row < static_cast<int>(filteredEntries.size()))
        {
            const auto id = filteredEntries[static_cast<size_t>(row)].id;
            library.removeEntry(id, true);
            if (currentSong.has_value() && currentSong->id == id)
                currentSong.reset();
            refreshLibraryView();
            updateStatus(juce::String::fromUTF8("Canción eliminada del catálogo (archivo original preservado)."));
        }
    };
    addAndMakeVisible(removeSongButton);

    externalLinksHeader.setText("BUSCAR EN WEB (SIN SCRAPING)", juce::dontSendNotification);
    externalLinksHeader.setFont(ds::monoFont(10.0f, true));
    externalLinksHeader.setColour(juce::Label::textColourId, ds::color::kTextMuted);
    addAndMakeVisible(externalLinksHeader);

    auto openExternal = [this](size_t linkIdx)
    {
        const auto links = omnitabs::TabSearchProviders::buildAuthorizedExternalLinks(searchBox.getText());
        if (linkIdx < links.size())
            juce::URL(links[linkIdx].url).launchInDefaultBrowser();
    };

    songsterrLinkButton.setButtonText("Songsterr");
    songsterrLinkButton.onClick = [openExternal] { openExternal(0); };
    addAndMakeVisible(songsterrLinkButton);

    ugLinkButton.setButtonText("Ultimate Guitar");
    ugLinkButton.onClick = [openExternal] { openExternal(1); };
    addAndMakeVisible(ugLinkButton);

    youtubeSearchLinkButton.setButtonText("YouTube");
    youtubeSearchLinkButton.onClick = [openExternal] { openExternal(2); };
    addAndMakeVisible(youtubeSearchLinkButton);

    // Right panel tab buttons
    rightTabMixerBtn.setButtonText("Mezclador");
    rightTabMixerBtn.onClick = [this] { setRightPanelTab(RightPanelTab::mixer); };
    addAndMakeVisible(rightTabMixerBtn);

    rightTabSoundBtn.setButtonText("Sonido SF2");
    rightTabSoundBtn.onClick = [this] { setRightPanelTab(RightPanelTab::soundfont); };
    addAndMakeVisible(rightTabSoundBtn);

    rightTabSyncBtn.setButtonText("Sync / Rig");
    rightTabSyncBtn.onClick = [this] { setRightPanelTab(RightPanelTab::sync); };
    addAndMakeVisible(rightTabSyncBtn);

    // Right Tab 1: Real Per-Track Mixer
    mixerModeBanner.setText(juce::String::fromUTF8("Modo Sintetizador MIDI: Mute, Solo y Volumen por pista en vivo (sin reiniciar)."), juce::dontSendNotification);
    mixerModeBanner.setFont(ds::uiFont(11.0f));
    mixerModeBanner.setColour(juce::Label::textColourId, ds::color::kTextSecondary);
    addAndMakeVisible(mixerModeBanner);

    masterSynthVolLabel.setText("Tab Master:", juce::dontSendNotification);
    masterSynthVolLabel.setFont(ds::monoFont(10.5f, true));
    addAndMakeVisible(masterSynthVolLabel);

    masterSynthVolSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    masterSynthVolSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 20);
    masterSynthVolSlider.setRange(0.0, 150.0, 1.0);
    masterSynthVolSlider.setTextValueSuffix("%");
    masterSynthVolSlider.setValue(85.0, juce::dontSendNotification);
    masterSynthVolSlider.onValueChange = [this]
    {
        const double v = masterSynthVolSlider.getValue() / 100.0;
        mixerModel.setMasterSynthVolume(v);
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setMasterVolume(" + juce::String(v, 3) + ");");
        if (currentSong.has_value())
            omnitabs::TrackMixerModel::saveForSong(appPaths, currentSong->id, mixerModel);
    };
    addAndMakeVisible(masterSynthVolSlider);

    externalVolLabel.setText("Audio Ext:", juce::dontSendNotification);
    externalVolLabel.setFont(ds::monoFont(10.5f, true));
    addAndMakeVisible(externalVolLabel);

    externalVolSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    externalVolSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 20);
    externalVolSlider.setRange(0.0, 100.0, 1.0);
    externalVolSlider.setTextValueSuffix("%");
    externalVolSlider.setValue(70.0, juce::dontSendNotification);
    externalVolSlider.setTooltip(juce::String::fromUTF8("Volumen independiente del audio local post-VST3 (no afecta a tu guitarra en AmpliTube)"));
    externalVolSlider.onValueChange = [this]
    {
        audioEngine.getBackingTrackPlayer().setVolumeLinear(static_cast<float>(externalVolSlider.getValue() / 100.0));
    };
    addAndMakeVisible(externalVolSlider);

    mixNoLeadBtn.setButtonText("Sin Guit.");
    mixNoLeadBtn.setTooltip(juce::String::fromUTF8("Silencia pistas de guitarra principal identificadas"));
    mixNoLeadBtn.onClick = [this]
    {
        const auto res = mixerModel.muteLeadGuitars();
        updateStatus(res.summary);
        rebuildMixerRows();
        pushFullMixToWebAndSave();
    };
    addAndMakeVisible(mixNoLeadBtn);

    mixSoloAccompBtn.setButtonText("Solo Acomp.");
    mixSoloAccompBtn.setTooltip(juce::String::fromUTF8("Pone en Solo las pistas de bajo, batería y rítmica"));
    mixSoloAccompBtn.onClick = [this]
    {
        const auto res = mixerModel.soloAccompaniment();
        updateStatus(res.summary);
        rebuildMixerRows();
        pushFullMixToWebAndSave();
    };
    addAndMakeVisible(mixSoloAccompBtn);

    mixMuteAllBtn.setButtonText("Mute Todas");
    mixMuteAllBtn.onClick = [this]
    {
        const auto res = mixerModel.muteAll();
        updateStatus(res.summary);
        rebuildMixerRows();
        pushFullMixToWebAndSave();
    };
    addAndMakeVisible(mixMuteAllBtn);

    mixRestoreBtn.setButtonText("Restaurar");
    mixRestoreBtn.onClick = [this]
    {
        const auto res = mixerModel.restoreAll();
        updateStatus(res.summary);
        rebuildMixerRows();
        pushFullMixToWebAndSave();
    };
    addAndMakeVisible(mixRestoreBtn);

    mixerViewport.setViewedComponent(&mixerListContainer, false);
    mixerViewport.setScrollBarsShown(true, false);
    addAndMakeVisible(mixerViewport);

    // Right Tab 2: SoundFont Manager & Diagnostics
    sfHeaderLabel.setText("BANCO DE SONIDO (SOUNDFONT SF2/SF3)", juce::dontSendNotification);
    sfHeaderLabel.setFont(ds::monoFont(11.0f, true));
    sfHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(sfHeaderLabel);

    soundFontBox.onChange = [this]
    {
        const int idx = soundFontBox.getSelectedItemIndex();
        const auto& cat = soundFontManager.getCatalog();
        if (idx >= 0 && idx < static_cast<int>(cat.size()))
        {
            const auto& chosen = cat[static_cast<size_t>(idx)];
            if (chosen.available && soundFontManager.setActiveSoundFontById(chosen.id))
            {
                ++soundFontNonce;
                refreshSoundFontDiagnostics();
                if (webPageReady && webView != nullptr)
                {
                    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadSoundFontUrl('./__active_soundfont?v="
                           + juce::String(soundFontNonce) + "', " + jsQuoted(chosen.id) + ");");
                }
                updateStatus("Cargando banco: " + chosen.displayName + "...");
            }
        }
    };
    addAndMakeVisible(soundFontBox);

    importSfButton.setButtonText("Importar SF2/SF3...");
    importSfButton.setTooltip(juce::String::fromUTF8("Importa un SoundFont local autorizado (.sf2 o .sf3, p. ej. FluidR3_GM.sf2 o GeneralUser-GS.sf2)"));
    importSfButton.onClick = [this] { importLocalSoundFontViaChooser(); };
    addAndMakeVisible(importSfButton);

    fallbackSfButton.setButtonText("Modo Ligero");
    fallbackSfButton.setTooltip(juce::String::fromUTF8("Cambiar al banco ligero offline sonivox.sf2 (1.29 MB)"));
    fallbackSfButton.onClick = [this]
    {
        if (soundFontManager.setActiveSoundFontById("sonivox"))
        {
            ++soundFontNonce;
            refreshSoundFontSelector();
            refreshSoundFontDiagnostics();
            if (webPageReady && webView != nullptr)
                evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadSoundFontUrl('./__active_soundfont?v="
                       + juce::String(soundFontNonce) + "', 'sonivox');");
            updateStatus("Activado modo ligero offline (sonivox.sf2).");
        }
    };
    addAndMakeVisible(fallbackSfButton);

    sfDiagnosticsBox.setMultiLine(true);
    sfDiagnosticsBox.setReadOnly(true);
    sfDiagnosticsBox.setFont(ds::monoFont(11.0f));
    sfDiagnosticsBox.setColour(juce::TextEditor::backgroundColourId, ds::color::kBgPanel);
    addAndMakeVisible(sfDiagnosticsBox);

    // Right Tab 3: Source, SyncMap & Rig Association
    sourceHeaderLabel.setText("FUENTE DE REPRODUCCION", juce::dontSendNotification);
    sourceHeaderLabel.setFont(ds::monoFont(11.0f, true));
    sourceHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(sourceHeaderLabel);

    clockModeBox.addItem("Sintetizador alphaTab (Offline)", 1);
    clockModeBox.addItem("Audio Local (Post-VST3 + AmpliTube)", 2);
    clockModeBox.addItem("YouTube IFrame Oficial (Visible)", 3);
    clockModeBox.setSelectedId(1, juce::dontSendNotification);
    clockModeBox.onChange = [this]
    {
        const int id = clockModeBox.getSelectedId();
        if (id == 1) setClockMode(omnitabs::SyncClockMode::alphaTabSynth);
        else if (id == 2) setClockMode(omnitabs::SyncClockMode::localAudioNative);
        else if (id == 3) setClockMode(omnitabs::SyncClockMode::youtubeIframe);
    };
    addAndMakeVisible(clockModeBox);

    loadLocalAudioButton.setButtonText("Cargar Audio Local...");
    loadLocalAudioButton.onClick = [this] { selectLocalAudioViaChooser(); };
    addAndMakeVisible(loadLocalAudioButton);

    alignAudioButton.setButtonText("Alinear (DTW)");
    alignAudioButton.setTooltip(juce::String::fromUTF8("Propone SyncPoints heurísticos fuera del hilo RT para revisión manual."));
    alignAudioButton.onClick = [this] { runAssistedLocalAlignment(); };
    addAndMakeVisible(alignAudioButton);

    youtubeUrlBox.setTextToShowWhenEmpty("URL o ID de YouTube (11 chars)...", ds::color::kTextMuted);
    addAndMakeVisible(youtubeUrlBox);

    loadYouTubeButton.setButtonText("Cargar YouTube");
    loadYouTubeButton.onClick = [this] { applyYouTubeUrlOrId(); };
    addAndMakeVisible(loadYouTubeButton);

    syncHeaderLabel.setText("EDITOR SYNC MAP", juce::dontSendNotification);
    syncHeaderLabel.setFont(ds::monoFont(11.0f, true));
    syncHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(syncHeaderLabel);

    addSyncPointButton.setButtonText("+ Anclar compas");
    addSyncPointButton.onClick = [this] { addSyncPointAtCurrentPosition(); };
    addAndMakeVisible(addSyncPointButton);

    undoSyncButton.setButtonText("Undo");
    undoSyncButton.onClick = [this]
    {
        if (activeSyncMap.undo())
        {
            pushSyncMapToWeb();
            refreshSyncPointsLabel();
        }
    };
    addAndMakeVisible(undoSyncButton);

    redoSyncButton.setButtonText("Redo");
    redoSyncButton.onClick = [this]
    {
        if (activeSyncMap.redo())
        {
            pushSyncMapToWeb();
            refreshSyncPointsLabel();
        }
    };
    addAndMakeVisible(redoSyncButton);

    saveSyncButton.setButtonText("Guardar Sync");
    saveSyncButton.onClick = [this]
    {
        if (!currentSong.has_value())
        {
            updateStatus(juce::String::fromUTF8("Carga primero una canción para guardar su SyncMap."));
            return;
        }
        activeSyncMap.songId = currentSong->id;
        if (library.saveSyncMap(activeSyncMap))
            updateStatus(juce::String::fromUTF8("SyncMap guardado correctamente."));
        else
            updateStatus(juce::String::fromUTF8("Error guardando SyncMap (revisa que los tiempos sean crecientes)."));
    };
    addAndMakeVisible(saveSyncButton);

    leadInLabel.setText("Lead-in (ms):", juce::dontSendNotification);
    leadInLabel.setFont(ds::uiFont(11.5f));
    addAndMakeVisible(leadInLabel);

    leadInSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    leadInSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 20);
    leadInSlider.setRange(-5000.0, 15000.0, 10.0);
    leadInSlider.setValue(0.0, juce::dontSendNotification);
    leadInSlider.onValueChange = [this]
    {
        activeSyncMap.setLeadInOffsetMs(leadInSlider.getValue());
        pushSyncMapToWeb();
    };
    addAndMakeVisible(leadInSlider);

    syncPointsPreview.setMultiLine(true);
    syncPointsPreview.setReadOnly(true);
    syncPointsPreview.setFont(ds::monoFont(11.0f));
    syncPointsPreview.setColour(juce::TextEditor::backgroundColourId, ds::color::kBgPanel);
    addAndMakeVisible(syncPointsPreview);

    rigAssocHeaderLabel.setText("ESCENA AMPLI / RIG", juce::dontSendNotification);
    rigAssocHeaderLabel.setFont(ds::monoFont(11.0f, true));
    rigAssocHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(rigAssocHeaderLabel);

    linkedSceneBox.setTextWhenNothingSelected("Sin escena asociada");
    linkedSceneBox.onChange = [this]
    {
        if (!currentSong.has_value()) return;
        const int idx = linkedSceneBox.getSelectedItemIndex();
        if (idx <= 0)
            currentSong->linkedSceneId.clear();
        else if (idx - 1 < static_cast<int>(cachedScenes.size()))
            currentSong->linkedSceneId = cachedScenes[static_cast<size_t>(idx - 1)].sceneId;
        library.upsertEntry(*currentSong);
    };
    addAndMakeVisible(linkedSceneBox);

    loadLinkedSceneButton.setButtonText("Cargar Escena");
    loadLinkedSceneButton.onClick = [this]
    {
        if (currentSong.has_value() && currentSong->linkedSceneId.isNotEmpty() && onLoadSceneRequested)
            onLoadSceneRequested(currentSong->linkedSceneId);
    };
    addAndMakeVisible(loadLinkedSceneButton);

    // Bottom transport bar
    playPauseButton.setButtonText("Play");
    playPauseButton.onClick = [this] { togglePlayPause(); };
    addAndMakeVisible(playPauseButton);

    stopButton.setButtonText("Stop");
    stopButton.onClick = [this] { stopPlayback(); };
    addAndMakeVisible(stopButton);

    quickAudioSourceButton.setButtonText("Audio: Sinte HQ");
    quickAudioSourceButton.setEnabled(false);
    quickAudioSourceButton.onClick = [this]
    {
        if (!currentSong.has_value())
            return;

        const auto mode = transport.getSnapshot().mode;
        if (mode == omnitabs::SyncClockMode::youtubeIframe)
        {
            clockModeBox.setSelectedId(1, juce::dontSendNotification);
            setClockMode(omnitabs::SyncClockMode::alphaTabSynth);
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.clearYouTubeVideo();");
            updateStatus(juce::String::fromUTF8("Audio cambiado a Sinte HQ (")
                         + soundFontManager.getActiveSoundFont().displayName + ").");
        }
        else if (currentSong->linkedYouTubeVideoId.isNotEmpty())
        {
            const auto vid = currentSong->linkedYouTubeVideoId;
            youtubeUrlBox.setText(vid, juce::dontSendNotification);
            clockModeBox.setSelectedId(3, juce::dontSendNotification);
            setClockMode(omnitabs::SyncClockMode::youtubeIframe);
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadYouTubeVideo(" + jsQuoted(vid) + ");");
            pushSyncMapToWeb();
            updateStatus(juce::String::fromUTF8("Audio real de YouTube activado (")
                         + vid + ", " + juce::String(static_cast<int>(activeSyncMap.getPoints().size())) + " pts sync).");
        }
        refreshQuickAudioSourceButton();
    };
    addAndMakeVisible(quickAudioSourceButton);

    speedLabel.setText("Vel:", juce::dontSendNotification);
    speedLabel.setFont(ds::monoFont(11.0f, true));
    addAndMakeVisible(speedLabel);

    speedSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    speedSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
    speedSlider.setRange(0.5, 1.5, 0.05);
    speedSlider.setValue(1.0, juce::dontSendNotification);
    speedSlider.onValueChange = [this] { applySpeedToEngine(speedSlider.getValue()); };
    addAndMakeVisible(speedSlider);

    loopToggle.setButtonText("Bucle A-B");
    loopToggle.onClick = [this] { applyLoopToEngine(); };
    addAndMakeVisible(loopToggle);

    loopALabel.setText("A:", juce::dontSendNotification);
    loopALabel.setFont(ds::monoFont(11.0f));
    addAndMakeVisible(loopALabel);
    loopAEditor.setText("1", juce::dontSendNotification);
    loopAEditor.setInputRestrictions(4, "0123456789");
    loopAEditor.onFocusLost = [this] { applyLoopToEngine(); };
    addAndMakeVisible(loopAEditor);

    loopBLabel.setText("B:", juce::dontSendNotification);
    loopBLabel.setFont(ds::monoFont(11.0f));
    addAndMakeVisible(loopBLabel);
    loopBEditor.setText("4", juce::dontSendNotification);
    loopBEditor.setInputRestrictions(4, "0123456789");
    loopBEditor.onFocusLost = [this] { applyLoopToEngine(); };
    addAndMakeVisible(loopBEditor);

    speedTrainerToggle.setButtonText("Speed Trainer");
    speedTrainerToggle.setTooltip(juce::String::fromUTF8("Incrementa +5% la velocidad cada 2 bucles completos."));
    speedTrainerToggle.onClick = [this]
    {
        omnitabs::SpeedTrainerSettings st;
        st.enabled = speedTrainerToggle.getToggleState();
        st.startSpeed = speedSlider.getValue();
        st.targetSpeed = 1.0;
        st.stepPercent = 0.05;
        st.loopsPerStep = 2;
        transport.setSpeedTrainer(st);
    };
    addAndMakeVisible(speedTrainerToggle);

    timeReadoutLabel.setText("00:00 | Compas 1", juce::dontSendNotification);
    timeReadoutLabel.setFont(ds::monoFont(12.0f, true));
    timeReadoutLabel.setColour(juce::Label::textColourId, ds::color::kTextPrimary);
    addAndMakeVisible(timeReadoutLabel);

    statusLabel.setText(juce::String::fromUTF8("OmniTabs listo."),
                        juce::dontSendNotification);
    statusLabel.setFont(ds::uiFont(11.5f));
    statusLabel.setColour(juce::Label::textColourId, ds::color::kTextMuted);
    addAndMakeVisible(statusLabel);

    refreshSyncPointsLabel();
    setRightPanelTab(RightPanelTab::mixer);
}

void OmniTabsComponent::ensureLibraryLoaded()
{
    if (libraryLoaded)
        return;

    libraryLoaded = true;
    library.load();
    refreshLibraryView();
}

OmniTabsComponent::~OmniTabsComponent()
{
    stopTimer();
    songsterrWindow.reset();
    cancelSongsterrIfRunning();
    songsterrHttpClient.reset();
    cancelAlignmentIfRunning();
    cancelBulkImportIfRunning();
    if (transport.getSnapshot().mode == omnitabs::SyncClockMode::localAudioNative)
        audioEngine.getBackingTrackPlayer().setPlaying(false);
    webView.reset();
}

void OmniTabsComponent::onModuleActivated(bool headlessCaptureMode)
{
    moduleActive = true;
    ensureLibraryLoaded();
    soundFontManager.setBundledAssetsDir(locateOmniTabsAssetsDir());
    refreshSoundFontSelector();
    refreshSoundFontDiagnostics();
    refreshSceneAssociations();
    statusLabel.setText(juce::String::fromUTF8("OmniTabs listo. Banco activo: ") + soundFontManager.getActiveSoundFont().displayName,
                        juce::dontSendNotification);
    if (!headlessCaptureMode)
        ensureWebViewCreated();
    // Performance optimization (v0.5.0): only run 20 Hz timer when syncing local audio playback
    const auto snap = transport.getSnapshot();
    if (snap.mode == omnitabs::SyncClockMode::localAudioNative && snap.state == omnitabs::TransportState::playing)
        startTimerHz(20);
}

void OmniTabsComponent::onModuleDeactivated()
{
    moduleActive = false;
    stopTimer();
    if (songsterrWindow != nullptr)
        songsterrWindow->setVisible(false);
}

juce::File OmniTabsComponent::locateOmniTabsAssetsDir() const
{
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    const juce::File candidates[] {
        exeDir.getChildFile("omnitabs_assets"),
        exeDir.getParentDirectory().getChildFile("omnitabs_assets"),
        juce::File::getCurrentWorkingDirectory().getChildFile("assets").getChildFile("omnitabs")
    };
    for (const auto& c : candidates)
    {
        if (c.getChildFile("index.html").existsAsFile())
            return c;
    }
    return exeDir.getChildFile("omnitabs_assets");
}

void OmniTabsComponent::ensureWebViewCreated()
{
    if (webViewInitialized)
        return;
    webViewInitialized = true;

    const auto profileDir = appPaths.getOmniTabsDir().getChildFile("webview2_profile");
    (void) profileDir.createDirectory();

    auto options = juce::WebBrowserComponent::Options{}
        .withBackend(juce::WebBrowserComponent::Options::Backend::webview2)
        .withWinWebView2Options(
            juce::WebBrowserComponent::Options::WinWebView2{}
                .withUserDataFolder(profileDir)
                .withBackgroundColour(ds::color::kBgMain)
                .withStatusBarDisabled())
        .withNativeIntegrationEnabled()
        .withResourceProvider(
            [this](const juce::String& path) { return handleWebResourceRequest(path); })
        .withEventListener(
            "omnitabsEvent",
            [this](const juce::var& payload) { handleWebEvent(payload); });

    webView = std::make_unique<juce::WebBrowserComponent>(options);
    addAndMakeVisible(*webView);
    webView->goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
    resized();
}

std::optional<juce::WebBrowserComponent::Resource> OmniTabsComponent::handleWebResourceRequest(const juce::String& urlPath)
{
    auto cleanPath = urlPath.trim();
    if (cleanPath.startsWithChar('/'))
        cleanPath = cleanPath.substring(1);
    const int qIdx = cleanPath.indexOfChar('?');
    if (qIdx >= 0)
        cleanPath = cleanPath.substring(0, qIdx);
    if (cleanPath.isEmpty())
        cleanPath = "index.html";

    if (cleanPath.contains("..") || cleanPath.contains(":") || cleanPath.startsWithChar('\\'))
        return std::nullopt;

    if (cleanPath == "__active_score")
    {
        std::vector<std::byte> copy;
        {
            std::lock_guard<std::mutex> lock(activeScoreMutex);
            copy = activeScoreBytes;
        }
        if (copy.empty())
            return std::nullopt;
        return juce::WebBrowserComponent::Resource { std::move(copy), "application/octet-stream" };
    }

    if (cleanPath == "__songsterr_pending_bundle")
    {
        std::string payloadCopy;
        {
            std::lock_guard<std::mutex> lock(pendingSongsterrMutex);
            payloadCopy = pendingSongsterrPayloadJson;
        }
        if (payloadCopy.empty())
            return std::nullopt;

        std::vector<std::byte> bytes(payloadCopy.size());
        std::memcpy(bytes.data(), payloadCopy.data(), payloadCopy.size());
        return juce::WebBrowserComponent::Resource { std::move(bytes), "application/json; charset=utf-8" };
    }

    if (cleanPath == "__active_soundfont")
    {
        const auto activeSf = soundFontManager.getActiveSoundFont();
        juce::File sfFile = activeSf.file;
        if (!sfFile.existsAsFile())
            sfFile = locateOmniTabsAssetsDir().getChildFile("vendor").getChildFile("soundfont").getChildFile("sonivox.sf2");

        juce::MemoryBlock mb;
        if (!sfFile.existsAsFile() || !sfFile.loadFileAsData(mb))
            return std::nullopt;

        std::vector<std::byte> bytes(mb.getSize());
        if (mb.getSize() > 0)
            std::memcpy(bytes.data(), mb.getData(), mb.getSize());

        return juce::WebBrowserComponent::Resource { std::move(bytes), "application/octet-stream" };
    }

    const auto rootDir = locateOmniTabsAssetsDir();
    const auto targetFile = rootDir.getChildFile(cleanPath);
    if (!targetFile.existsAsFile())
        return std::nullopt;

    juce::MemoryBlock mb;
    if (!targetFile.loadFileAsData(mb))
        return std::nullopt;

    std::vector<std::byte> bytes(mb.getSize());
    if (mb.getSize() > 0)
        std::memcpy(bytes.data(), mb.getData(), mb.getSize());

    return juce::WebBrowserComponent::Resource { std::move(bytes), guessMimeType(cleanPath).toStdString() };
}

void OmniTabsComponent::handleWebEvent(const juce::var& payload)
{
    auto* obj = payload.getDynamicObject();
    if (obj == nullptr)
        return;

    const auto type = obj->getProperty("type").toString();
    if (type == "ready")
    {
        webPageReady = true;
        if (pendingSongsterrConvert)
        {
            triggerPendingSongsterrConversion();
        }
        else if (pendingScoreLoad)
        {
            pendingScoreLoad = false;
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadScoreUrl('./__active_score?v="
                   + juce::String(activeScoreNonce) + "');");
        }
        else if (!currentSong.has_value())
        {
            loadDemoFixture(true);
        }
    }
    else if (type == "soundFontStatus")
    {
        const bool ok = static_cast<bool>(obj->getProperty("ok"));
        if (ok)
        {
            lastSfLoadTimeMs = static_cast<int>(obj->getProperty("loadTimeMs"));
            const int sr = static_cast<int>(obj->getProperty("sampleRate"));
            if (sr >= 8000) lastSynthSampleRate = sr;
            lastSfLoadStatus = "CARGADO OK (" + juce::String(lastSfLoadTimeMs) + " ms @ " + juce::String(lastSynthSampleRate) + " Hz)";
            updateStatus("SoundFont listo: " + soundFontManager.getActiveSoundFont().displayName
                         + " (" + juce::String(lastSfLoadTimeMs) + " ms)");
        }
        else
        {
            const auto err = obj->getProperty("message").toString();
            lastSfLoadStatus = "ERROR: " + err + " -> Fallback offline";
            if (soundFontManager.getActiveSoundFontId() != "sonivox" && soundFontManager.fallbackToSafeOfflineBank())
            {
                ++soundFontNonce;
                refreshSoundFontSelector();
                evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadSoundFontUrl('./__active_soundfont?v="
                       + juce::String(soundFontNonce) + "', " + jsQuoted(soundFontManager.getActiveSoundFontId()) + ");");
            }
            updateStatus("Fallo SoundFont (" + err + "). Aplicado fallback seguro.");
        }
        refreshSoundFontDiagnostics();
    }
    else if (type == "scoreLoaded")
    {
        trackBox.clear(juce::dontSendNotification);
        std::vector<omnitabs::TrackMixState> newTracks;
        if (auto* tracks = obj->getProperty("tracks").getArray())
        {
            int id = 1;
            int idx = 0;
            for (const auto& t : *tracks)
            {
                if (auto* to = t.getDynamicObject())
                {
                    const auto tName = to->getProperty("name").toString();
                    trackBox.addItem(tName, id++);

                    omnitabs::TrackMixState ts;
                    ts.trackIndex = idx;
                    ts.name = tName;
                    ts.stableTrackId = omnitabs::TrackMixerModel::makeStableTrackId(idx, tName);
                    ts.isPercussion = static_cast<bool>(to->getProperty("isPercussion"));
                    ts.gmProgram = static_cast<int>(to->getProperty("program"));
                    ts.primaryChannel = static_cast<int>(to->getProperty("primaryChannel"));
                    ts.secondaryChannel = static_cast<int>(to->getProperty("secondaryChannel"));
                    ts.instrumentName = omnitabs::TrackMixerModel::gmProgramLabel(ts.gmProgram, ts.isPercussion);
                    ts.volume = 1.0;
                    newTracks.push_back(std::move(ts));
                    ++idx;
                }
            }
        }

        mixerModel.setTracks(newTracks);
        if (currentSong.has_value())
            omnitabs::TrackMixerModel::loadAndApplyForSong(appPaths, currentSong->id, mixerModel);

        masterSynthVolSlider.setValue(std::round(mixerModel.getMasterSynthVolume() * 100.0), juce::dontSendNotification);
        rebuildMixerRows();
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.applyFullMixState("
               + jsQuoted(mixerModel.toAlphaTabBridgeJson()) + ");");

        if (trackBox.getNumItems() > 0)
        {
            const int pref = currentSong.has_value()
                ? std::clamp(currentSong->preferredTrackIndex, 0, trackBox.getNumItems() - 1) : 0;
            trackBox.setSelectedItemIndex(pref, juce::dontSendNotification);
            if (pref > 0)
                evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setTrack(" + juce::String(pref) + ");");
        }

        const int bars = static_cast<int>(obj->getProperty("barCount"));
        const double tempo = static_cast<double>(obj->getProperty("tempo"));
        if (tempo >= 20.0 && tempo <= 400.0)
            activeSyncMap.defaultTempoBpm = tempo;
        if (bars > 0)
            loopBEditor.setText(juce::String(std::min(4, bars)), juce::dontSendNotification);
        pushSyncMapToWeb();
        refreshSoundFontDiagnostics();
        updateStatus(juce::String::fromUTF8("Partitura cargada: ")
                     + obj->getProperty("title").toString()
                     + " (" + juce::String(newTracks.size()) + " pistas, " + juce::String(bars)
                     + " compases, " + juce::String(static_cast<int>(std::round(tempo))) + " BPM)");
    }
    else if (type == "positionChanged")
    {
        lastWebMediaTimeMs = static_cast<double>(obj->getProperty("currentTimeMs"));
        double seekBack = -1.0;
        transport.onClockTimeUpdate(transport.getSessionGeneration(), lastWebMediaTimeMs, activeSyncMap, seekBack);
        const auto snap = transport.getSnapshot();
        timeReadoutLabel.setText(formatTimeMs(snap.mediaTimeMs) + " | Compas " + juce::String(snap.currentBarIndex + 1),
                                 juce::dontSendNotification);
    }
    else if (type == "stateChanged")
    {
        const bool playing = static_cast<bool>(obj->getProperty("playing"));
        transport.setState(playing ? omnitabs::TransportState::playing : omnitabs::TransportState::paused);
        playPauseButton.setButtonText(playing ? "Pausa" : "Play");
    }
    else if (type == "beatClicked")
    {
        lastClickedBarIndex = std::max(0, static_cast<int>(obj->getProperty("barIndex")));
        lastClickedBarPosition = std::clamp(static_cast<double>(obj->getProperty("barPosition")), 0.0, 0.999);
        const auto mode = transport.getSnapshot().mode;
        if (mode == omnitabs::SyncClockMode::localAudioNative)
        {
            const double targetMs = transport.computeSeekMediaMsForBar(
                static_cast<double>(lastClickedBarIndex) + lastClickedBarPosition, activeSyncMap);
            audioEngine.getBackingTrackPlayer().seekSeconds(targetMs / 1000.0);
        }
        else if (mode == omnitabs::SyncClockMode::youtubeIframe)
        {
            const double targetMs = transport.computeSeekMediaMsForBar(
                static_cast<double>(lastClickedBarIndex) + lastClickedBarPosition, activeSyncMap);
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.seekMs(" + juce::String(targetMs, 1) + ");");
        }
    }
    else if (type == "youtubeState")
    {
        const auto st = obj->getProperty("state").toString();
        if (st == "playing")
        {
            transport.setState(omnitabs::TransportState::playing);
            playPauseButton.setButtonText("Pausa");
        }
        else if (st == "paused" || st == "ended")
        {
            transport.setState(omnitabs::TransportState::paused);
            playPauseButton.setButtonText("Play");
        }
        else if (st == "buffering")
        {
            transport.setState(omnitabs::TransportState::buffering);
        }
        else if (st == "error")
        {
            transport.setState(omnitabs::TransportState::error);
            updateStatus(juce::String::fromUTF8("Error de YouTube IFrame (verifica red o si el vídeo permite inserción)."));
        }
    }
    else if (type == "youtubePosition")
    {
        lastWebMediaTimeMs = static_cast<double>(obj->getProperty("currentTimeMs"));
        double seekBack = -1.0;
        if (transport.onClockTimeUpdate(transport.getSessionGeneration(), lastWebMediaTimeMs, activeSyncMap, seekBack))
        {
            if (seekBack >= 0.0)
            {
                evalJs("window.OmniTabsBridge && window.OmniTabsBridge.seekMs(" + juce::String(seekBack, 1) + ");");
                const double newSpd = transport.getSnapshot().playbackSpeed;
                speedSlider.setValue(newSpd, juce::dontSendNotification);
                evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setSpeed(" + juce::String(newSpd, 2) + ");");
            }
            const auto snap = transport.getSnapshot();
            timeReadoutLabel.setText(formatTimeMs(snap.mediaTimeMs) + " | Compas " + juce::String(snap.currentBarIndex + 1),
                                     juce::dontSendNotification);
        }
    }
    else if (type == "songsterrConverted")
    {
        handleSongsterrConvertedEvent(*obj);
    }
    else if (type == "error")
    {
        updateStatus("alphaTab: " + obj->getProperty("message").toString());
    }
}

void OmniTabsComponent::evalJs(const juce::String& script)
{
    if (webView != nullptr)
        webView->evaluateJavascript(script);
}

void OmniTabsComponent::timerCallback()
{
    if (!moduleActive)
        return;

    if (auto* topWin = dynamic_cast<juce::DocumentWindow*>(getTopLevelComponent()))
    {
        if (topWin->isMinimised())
            return;
    }

    const auto snap = transport.getSnapshot();
    if (snap.mode == omnitabs::SyncClockMode::localAudioNative)
    {
        const auto bt = audioEngine.getBackingTrackPlayer().getTelemetry();
        if (bt.loaded)
        {
            const double posMs = bt.positionSeconds * 1000.0;
            lastWebMediaTimeMs = posMs;
            double seekBack = -1.0;
            if (transport.onClockTimeUpdate(snap.sessionGeneration, posMs, activeSyncMap, seekBack))
            {
                if (seekBack >= 0.0)
                {
                    audioEngine.getBackingTrackPlayer().seekSeconds(seekBack / 1000.0);
                    const double newSpd = transport.getSnapshot().playbackSpeed;
                    audioEngine.getBackingTrackPlayer().setPlaybackSpeed(newSpd);
                    speedSlider.setValue(newSpd, juce::dontSendNotification);
                }
                evalJs("window.OmniTabsBridge && window.OmniTabsBridge.updateExternalPositionMs(" + juce::String(posMs, 1) + ");");
                const auto updated = transport.getSnapshot();
                timeReadoutLabel.setText(formatTimeMs(updated.mediaTimeMs) + " | Compas " + juce::String(updated.currentBarIndex + 1),
                                         juce::dontSendNotification);
            }
            playPauseButton.setButtonText(bt.playing ? "Pausa" : "Play");
        }
    }
}

void OmniTabsComponent::setRightPanelTab(RightPanelTab tab)
{
    activeRightTab = tab;
    rightTabMixerBtn.setColour(juce::TextButton::buttonColourId,
        tab == RightPanelTab::mixer ? ds::color::kSelection : ds::color::kBgElevated);
    rightTabSoundBtn.setColour(juce::TextButton::buttonColourId,
        tab == RightPanelTab::soundfont ? ds::color::kSelection : ds::color::kBgElevated);
    rightTabSyncBtn.setColour(juce::TextButton::buttonColourId,
        tab == RightPanelTab::sync ? ds::color::kSelection : ds::color::kBgElevated);
    resized();
}

void OmniTabsComponent::rebuildMixerRows()
{
    mixerRows.clear();
    mixerListContainer.removeAllChildren();

    const auto& tracks = mixerModel.getTracks();
    const int rowH = 68;
    const int width = std::max(240, mixerViewport.getWidth() - 14);
    int y = 0;

    for (size_t i = 0; i < tracks.size(); ++i)
    {
        const bool audible = mixerModel.isTrackEffectivelyAudible(static_cast<int>(i));
        auto row = std::make_unique<TrackMixerRow>(tracks[i], audible);
        row->onViewClicked = [this](int idx)
        {
            trackBox.setSelectedItemIndex(idx, juce::dontSendNotification);
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setTrack(" + juce::String(idx) + ");");
        };
        row->onMuteToggled = [this](int idx, bool muted)
        {
            mixerModel.setTrackMute(idx, muted);
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setTrackMute("
                   + juce::String(idx) + ", " + (muted ? "true" : "false") + ");");
            if (currentSong.has_value())
                omnitabs::TrackMixerModel::saveForSong(appPaths, currentSong->id, mixerModel);
            juce::Component::SafePointer<OmniTabsComponent> safeThis(this);
            juce::MessageManager::callAsync([safeThis] { if (safeThis != nullptr) safeThis->rebuildMixerRows(); });
        };
        row->onSoloToggled = [this](int idx, bool solo)
        {
            mixerModel.setTrackSolo(idx, solo);
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setTrackSolo("
                   + juce::String(idx) + ", " + (solo ? "true" : "false") + ");");
            if (currentSong.has_value())
                omnitabs::TrackMixerModel::saveForSong(appPaths, currentSong->id, mixerModel);
            juce::Component::SafePointer<OmniTabsComponent> safeThis(this);
            juce::MessageManager::callAsync([safeThis] { if (safeThis != nullptr) safeThis->rebuildMixerRows(); });
        };
        row->onVolumeChanged = [this](int idx, double vol)
        {
            mixerModel.setTrackVolume(idx, vol);
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setTrackVolume("
                   + juce::String(idx) + ", " + juce::String(vol, 3) + ");");
            if (currentSong.has_value())
                omnitabs::TrackMixerModel::saveForSong(appPaths, currentSong->id, mixerModel);
        };
        row->setBounds(0, y, width, rowH - 4);
        mixerListContainer.addAndMakeVisible(*row);
        mixerRows.push_back(std::move(row));
        y += rowH;
    }

    mixerListContainer.setSize(width, std::max(y, 60));
}

void OmniTabsComponent::pushFullMixToWebAndSave()
{
    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.applyFullMixState("
           + jsQuoted(mixerModel.toAlphaTabBridgeJson()) + ");");
    if (currentSong.has_value())
        omnitabs::TrackMixerModel::saveForSong(appPaths, currentSong->id, mixerModel);
}

void OmniTabsComponent::refreshSoundFontSelector()
{
    soundFontBox.clear(juce::dontSendNotification);
    const auto& cat = soundFontManager.getCatalog();
    const auto activeId = soundFontManager.getActiveSoundFontId();
    int selectedIdx = 0;
    for (size_t i = 0; i < cat.size(); ++i)
    {
        const auto& d = cat[i];
        const double mb = static_cast<double>(d.sizeBytes) / (1024.0 * 1024.0);
        const auto label = d.displayName
                         + " [" + (d.available ? (juce::String(mb, 1) + " MB") : "No instalado") + "]";
        soundFontBox.addItem(label, static_cast<int>(i) + 1);
        if (d.id == activeId)
            selectedIdx = static_cast<int>(i);
    }
    if (soundFontBox.getNumItems() > 0)
        soundFontBox.setSelectedItemIndex(selectedIdx, juce::dontSendNotification);
}

void OmniTabsComponent::refreshSoundFontDiagnostics()
{
    const auto d = soundFontManager.getActiveSoundFont();
    const double mb = static_cast<double>(d.sizeBytes) / (1024.0 * 1024.0);
    juce::String txt;
    txt << "Motor: alphaTab 1.9.0 (alphaSynth SF2/SF3)\n"
        << "Banco activo: " << d.displayName << "\n"
        << "Nivel: " << d.tier << " | Formato: " << d.format.toUpperCase() << "\n"
        << "Tamano: " << juce::String(mb, 2) << " MB\n"
        << "Presets: " << d.presetCount << " | Muestras: " << d.sampleCount << "\n"
        << "Licencia: " << d.license << "\n"
        << "Origen: " << d.origin << "\n"
        << "Estado: " << lastSfLoadStatus << "\n"
        << "Pistas en partitura: " << static_cast<int>(mixerModel.getTracks().size()) << "\n";

    for (const auto& t : mixerModel.getTracks())
        txt << "  #" << (t.trackIndex + 1) << " " << t.name << " [" << t.instrumentName << "]\n";

    sfDiagnosticsBox.setText(txt, false);
}

void OmniTabsComponent::importLocalSoundFontViaChooser()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        juce::String::fromUTF8("Importar SoundFont local (.sf2 / .sf3)"),
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
        "*.sf2;*.sf3");

    auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    activeChooser->launchAsync(flags, [this](const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (!file.existsAsFile()) return;

        const auto res = soundFontManager.importLocalSoundFont(file);
        if (!res.ok)
        {
            updateStatus("Error importando SoundFont: " + res.errorMessage);
            return;
        }
        ++soundFontNonce;
        refreshSoundFontSelector();
        refreshSoundFontDiagnostics();
        if (webPageReady && webView != nullptr)
        {
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadSoundFontUrl('./__active_soundfont?v="
                   + juce::String(soundFontNonce) + "', " + jsQuoted(res.descriptor.id) + ");");
        }
        updateStatus("SoundFont importado: " + res.descriptor.displayName);
    });
}

void OmniTabsComponent::refreshLibraryView()
{
    const auto q = searchBox.getText();
    if (activeLibraryFilter == LibraryFilter::queue)
    {
        filteredQueueEntries.clear();
        const auto normQ = omnitabs::SongLibrary::normalizeSearchText(q);
        for (const auto& item : library.getQueue())
        {
            if (normQ.isEmpty()
                || omnitabs::SongLibrary::normalizeSearchText(item.artist + " " + item.title).contains(normQ))
            {
                filteredQueueEntries.push_back(item);
            }
        }
    }
    else
    {
        filteredEntries = library.search(q,
                                         activeLibraryFilter == LibraryFilter::favorites,
                                         activeLibraryFilter == LibraryFilter::missing);
    }

    auto styleFilter = [this](juce::TextButton& btn, LibraryFilter f)
    {
        btn.setColour(juce::TextButton::buttonColourId,
            activeLibraryFilter == f ? ds::color::kSelection : ds::color::kBgElevated);
    };
    styleFilter(filterAllBtn, LibraryFilter::all);
    styleFilter(filterFavBtn, LibraryFilter::favorites);
    styleFilter(filterQueueBtn, LibraryFilter::queue);
    styleFilter(filterMissingBtn, LibraryFilter::missing);

    libraryListBox.updateContent();
    libraryListBox.repaint();
}

void OmniTabsComponent::refreshSceneAssociations()
{
    cachedScenes = sceneManager.listScenes();
    linkedSceneBox.clear(juce::dontSendNotification);
    linkedSceneBox.addItem("Sin escena asociada", 1);
    int selectedId = 1;
    for (size_t i = 0; i < cachedScenes.size(); ++i)
    {
        const int id = static_cast<int>(i) + 2;
        linkedSceneBox.addItem(cachedScenes[i].name, id);
        if (currentSong.has_value() && cachedScenes[i].sceneId == currentSong->linkedSceneId)
            selectedId = id;
    }
    linkedSceneBox.setSelectedId(selectedId, juce::dontSendNotification);
}

void OmniTabsComponent::loadSongEntry(const omnitabs::SongLibraryEntry& entry)
{
    const juce::File scoreFile(entry.managedScorePath);
    if (!scoreFile.existsAsFile())
    {
        updateStatus(juce::String::fromUTF8("Archivo no encontrado. Usa 'Más... -> Relocalizar' para reparar la ruta."));
        return;
    }

    if (library.hasManagedScoreHashChanged(entry))
        updateStatus(juce::String::fromUTF8("Aviso: el archivo de partitura cambió su SHA-256 desde la importación."));

    juce::MemoryBlock mb;
    if (!scoreFile.loadFileAsData(mb))
    {
        updateStatus(juce::String::fromUTF8("No se pudo leer la partitura desde disco."));
        return;
    }

    currentSong = entry;
    library.touchLastOpened(entry.id);
    transport.beginNewSession(transport.getSnapshot().mode, entry.preferredSpeed);

    omnitabs::SyncMap loadedMap;
    if (library.loadSyncMap(entry.id, loadedMap))
    {
        activeSyncMap = std::move(loadedMap);
    }
    else
    {
        activeSyncMap = {};
        activeSyncMap.songId = entry.id;
        activeSyncMap.defaultTempoBpm = entry.initialTempoBpm > 20.0 ? entry.initialTempoBpm : 120.0;
    }
    leadInSlider.setValue(activeSyncMap.leadInOffsetMs, juce::dontSendNotification);
    refreshSyncPointsLabel();
    refreshSceneAssociations();

    if (entry.linkedYouTubeVideoId.isNotEmpty())
    {
        youtubeUrlBox.setText(entry.linkedYouTubeVideoId, juce::dontSendNotification);
    }
    else
    {
        youtubeUrlBox.setText({}, juce::dontSendNotification);
        if (transport.getSnapshot().mode == omnitabs::SyncClockMode::youtubeIframe)
        {
            clockModeBox.setSelectedId(1, juce::dontSendNotification);
            setClockMode(omnitabs::SyncClockMode::alphaTabSynth);
            evalJs("window.OmniTabsBridge && window.OmniTabsBridge.clearYouTubeVideo();");
        }
    }
    refreshQuickAudioSourceButton();

    {
        std::lock_guard<std::mutex> lock(activeScoreMutex);
        activeScoreBytes.resize(mb.getSize());
        if (mb.getSize() > 0)
            std::memcpy(activeScoreBytes.data(), mb.getData(), mb.getSize());
        ++activeScoreNonce;
    }

    if (webPageReady && webView != nullptr)
    {
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadScoreUrl('./__active_score?v="
               + juce::String(activeScoreNonce) + "');");
    }
    else
    {
        pendingScoreLoad = true;
    }
}

void OmniTabsComponent::loadDemoFixture(bool quartet4Track)
{
    const auto name = quartet4Track ? "omnitube_quartet_test.musicxml" : "omnitube_demo_riff.musicxml";
    const auto demoFile = locateOmniTabsAssetsDir().getChildFile("fixtures").getChildFile(name);
    if (!demoFile.existsAsFile())
    {
        updateStatus(juce::String::fromUTF8("Fixture demo no encontrado en omnitabs_assets/fixtures/."));
        return;
    }
    importScoreFile(demoFile);
}

void OmniTabsComponent::importScoresViaChooser()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        juce::String::fromUTF8("Importar una o varias partituras Guitar Pro / MusicXML"),
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
        "*.gp;*.gpx;*.gp5;*.gp4;*.gp3;*.musicxml;*.xml;*.mxl");

    auto flags = juce::FileBrowserComponent::openMode
               | juce::FileBrowserComponent::canSelectFiles
               | juce::FileBrowserComponent::canSelectMultipleItems;
    activeChooser->launchAsync(flags, [this](const juce::FileChooser& fc)
    {
        const auto files = fc.getResults();
        if (files.isEmpty()) return;
        if (files.size() == 1)
        {
            importScoreFile(files[0]);
            return;
        }
        startBackgroundBulkImport([files](omnitabs::SongLibrary& lib, const std::atomic<bool>& cancel)
        {
            return omnitabs::BulkLibraryImporter::importFiles(lib, files, omnitabs::BulkImportMode::copyToManagedLibrary, &cancel);
        }, "archivos");
    });
}

void OmniTabsComponent::importDirectoryViaChooser(omnitabs::BulkImportMode mode)
{
    activeChooser = std::make_unique<juce::FileChooser>(
        juce::String::fromUTF8("Seleccionar carpeta de tablaturas para importación recursiva"),
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory));

    auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories;
    activeChooser->launchAsync(flags, [this, mode](const juce::FileChooser& fc)
    {
        const auto dir = fc.getResult();
        if (!dir.isDirectory()) return;
        startBackgroundBulkImport([dir, mode](omnitabs::SongLibrary& lib, const std::atomic<bool>& cancel)
        {
            return omnitabs::BulkLibraryImporter::importDirectory(lib, dir, mode, &cancel);
        }, "carpeta");
    });
}

void OmniTabsComponent::importZipViaChooser()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        juce::String::fromUTF8("Importar archivo ZIP de colección de tablaturas"),
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
        "*.zip");

    auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    activeChooser->launchAsync(flags, [this](const juce::FileChooser& fc)
    {
        const auto zip = fc.getResult();
        if (!zip.existsAsFile()) return;
        startBackgroundBulkImport([zip](omnitabs::SongLibrary& lib, const std::atomic<bool>& cancel)
        {
            return omnitabs::BulkLibraryImporter::importZipCollection(lib, zip, &cancel);
        }, "ZIP");
    });
}

void OmniTabsComponent::cancelBulkImportIfRunning()
{
    bulkCancelFlag.store(true, std::memory_order_relaxed);
    if (bulkThread != nullptr && bulkThread->joinable())
        bulkThread->join();
    bulkThread.reset();
    bulkRunning.store(false, std::memory_order_relaxed);
}

void OmniTabsComponent::startBackgroundBulkImport(
    std::function<omnitabs::BulkImportSummary(omnitabs::SongLibrary&, const std::atomic<bool>&)> job,
    const juce::String& label)
{
    if (bulkRunning.load(std::memory_order_relaxed))
    {
        cancelBulkImportIfRunning();
        updateStatus(juce::String::fromUTF8("Importación masiva cancelada."));
        return;
    }

    // Bug fix (v0.5.0): join any previously completed std::thread before reassigning to prevent std::terminate()
    if (bulkThread != nullptr && bulkThread->joinable())
        bulkThread->join();
    bulkThread.reset();

    bulkCancelFlag.store(false, std::memory_order_relaxed);
    bulkRunning.store(true, std::memory_order_relaxed);
    updateStatus("Importando " + label + " en segundo plano...");

    const auto pathsCopy = appPaths;
    juce::Component::SafePointer<OmniTabsComponent> safeThis(this);
    bulkThread = std::make_unique<std::thread>([safeThis, pathsCopy, job = std::move(job)]()
    {
        omnitabs::SongLibrary workerLib(pathsCopy);
        workerLib.load();
        std::atomic<bool> fallbackCancel { true };
        const std::atomic<bool>& cancelRef = (safeThis != nullptr) ? safeThis->bulkCancelFlag : fallbackCancel;
        const auto summary = job(workerLib, cancelRef);
        juce::MessageManager::callAsync([safeThis, summary]()
        {
            if (safeThis == nullptr) return;
            safeThis->bulkRunning.store(false, std::memory_order_relaxed);
            safeThis->library.load();
            safeThis->refreshLibraryView();
            safeThis->updateStatus(
                juce::String::fromUTF8("Importación: ") + juce::String(summary.importedCount)
                + " nuevas, " + juce::String(summary.duplicatesSkipped) + " duplicadas, "
                + juce::String(summary.unchangedSkipped) + " sin cambios, "
                + juce::String(summary.errorCount) + " errores ("
                + juce::String(static_cast<int>(std::round(summary.elapsedMs))) + " ms).");
        });
    });
}

void OmniTabsComponent::showBulkLibraryMoreMenu()
{
    juce::PopupMenu menu;
    menu.addItem(1, juce::String::fromUTF8("Indexar carpeta en su ubicación (sin copiar)"));
    menu.addItem(2, juce::String::fromUTF8("Añadir carpeta vigilada..."));
    menu.addItem(3, juce::String::fromUTF8("Actualizar índice de carpetas vigiladas"));
    menu.addSeparator();
    menu.addItem(4, juce::String::fromUTF8("Importar lista / playlist a cola (TXT/CSV/JSON)..."));
    menu.addItem(5, juce::String::fromUTF8("Importar manifiesto JSON..."));
    menu.addItem(6, juce::String::fromUTF8("Exportar manifiesto JSON..."));
    menu.addItem(7, juce::String::fromUTF8("Exportar manifiesto CSV..."));
    menu.addSeparator();
    menu.addItem(8, juce::String::fromUTF8("Comprobar archivos faltantes"));
    menu.addItem(9, juce::String::fromUTF8("Relocalizar archivo de canción seleccionada..."));

    juce::Component::SafePointer<OmniTabsComponent> safeThis(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&moreLibraryButton),
                       [safeThis](int choice)
    {
        if (safeThis == nullptr || choice == 0) return;

        if (choice == 1)
        {
            safeThis->importDirectoryViaChooser(omnitabs::BulkImportMode::indexInPlace);
        }
        else if (choice == 2)
        {
            safeThis->activeChooser = std::make_unique<juce::FileChooser>(
                juce::String::fromUTF8("Añadir carpeta vigilada de tablaturas"),
                juce::File::getSpecialLocation(juce::File::userDocumentsDirectory));
            safeThis->activeChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [safeThis](const juce::FileChooser& fc)
            {
                if (safeThis == nullptr) return;
                const auto dir = fc.getResult();
                if (dir.isDirectory() && safeThis->library.addWatchedFolder(dir))
                    safeThis->updateStatus("Carpeta vigilada añadida: " + dir.getFileName());
            });
        }
        else if (choice == 3)
        {
            const auto folders = safeThis->library.getWatchedFolders();
            if (folders.isEmpty())
            {
                safeThis->updateStatus(juce::String::fromUTF8("No hay carpetas vigiladas configuradas todavía."));
                return;
            }
            safeThis->startBackgroundBulkImport([folders](omnitabs::SongLibrary& lib, const std::atomic<bool>& cancel)
            {
                omnitabs::BulkImportSummary total;
                for (const auto& f : folders)
                {
                    if (cancel.load(std::memory_order_relaxed)) break;
                    const auto s = omnitabs::BulkLibraryImporter::importDirectory(
                        lib, juce::File(f), omnitabs::BulkImportMode::indexInPlace, &cancel);
                    total.scannedFiles += s.scannedFiles;
                    total.importedCount += s.importedCount;
                    total.duplicatesSkipped += s.duplicatesSkipped;
                    total.unchangedSkipped += s.unchangedSkipped;
                    total.errorCount += s.errorCount;
                    total.elapsedMs += s.elapsedMs;
                }
                return total;
            }, "carpetas vigiladas");
        }
        else if (choice == 4)
        {
            safeThis->activeChooser = std::make_unique<juce::FileChooser>(
                juce::String::fromUTF8("Importar lista de canciones / playlist (TXT, CSV, JSON)"),
                juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                "*.txt;*.csv;*.json");
            safeThis->activeChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [safeThis](const juce::FileChooser& fc)
            {
                if (safeThis == nullptr) return;
                const auto f = fc.getResult();
                if (!f.existsAsFile()) return;
                juce::String msg;
                omnitabs::BulkLibraryImporter::importSongListToQueue(safeThis->library, f, msg);
                safeThis->activeLibraryFilter = LibraryFilter::queue;
                safeThis->refreshLibraryView();
                safeThis->updateStatus(msg);
            });
        }
        else if (choice == 5)
        {
            safeThis->activeChooser = std::make_unique<juce::FileChooser>(
                juce::String::fromUTF8("Importar manifiesto JSON de OmniTabs"),
                juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                "*.json");
            safeThis->activeChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [safeThis](const juce::FileChooser& fc)
            {
                if (safeThis == nullptr) return;
                const auto f = fc.getResult();
                if (!f.existsAsFile()) return;
                const auto s = omnitabs::BulkLibraryImporter::importManifestJson(safeThis->library, f);
                safeThis->refreshLibraryView();
                safeThis->updateStatus("Manifiesto importado: " + juce::String(s.importedCount) + " canciones.");
            });
        }
        else if (choice == 6 || choice == 7)
        {
            const bool isCsv = (choice == 7);
            safeThis->activeChooser = std::make_unique<juce::FileChooser>(
                isCsv ? "Exportar manifiesto CSV" : "Exportar manifiesto JSON",
                juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                    .getChildFile(isCsv ? "omnitabs_manifest.csv" : "omnitabs_manifest.json"),
                isCsv ? "*.csv" : "*.json");
            safeThis->activeChooser->launchAsync(
                juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                [safeThis, isCsv](const juce::FileChooser& fc)
            {
                if (safeThis == nullptr) return;
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                const bool ok = isCsv
                    ? omnitabs::BulkLibraryImporter::exportManifestCsv(safeThis->library, f)
                    : omnitabs::BulkLibraryImporter::exportManifestJson(safeThis->library, f);
                safeThis->updateStatus(ok ? ("Manifiesto exportado: " + f.getFileName()) : "Error exportando manifiesto.");
            });
        }
        else if (choice == 8)
        {
            const int missing = safeThis->library.checkMissingFiles();
            safeThis->refreshLibraryView();
            safeThis->updateStatus("Comprobación completada: " + juce::String(missing) + " archivo(s) faltante(s).");
        }
        else if (choice == 9)
        {
            const int row = safeThis->libraryListBox.getSelectedRow();
            if (safeThis->activeLibraryFilter == LibraryFilter::queue || row < 0
                || row >= static_cast<int>(safeThis->filteredEntries.size()))
            {
                safeThis->updateStatus(juce::String::fromUTF8("Selecciona primero una canción en la biblioteca."));
                return;
            }
            const auto songId = safeThis->filteredEntries[static_cast<size_t>(row)].id;
            safeThis->activeChooser = std::make_unique<juce::FileChooser>(
                juce::String::fromUTF8("Relocalizar archivo de partitura"),
                juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                "*.gp;*.gpx;*.gp5;*.gp4;*.gp3;*.musicxml;*.xml;*.mxl");
            safeThis->activeChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [safeThis, songId](const juce::FileChooser& fc)
            {
                if (safeThis == nullptr) return;
                const auto f = fc.getResult();
                if (!f.existsAsFile()) return;
                juce::String err;
                if (safeThis->library.relocateScoreFile(songId, f, err))
                {
                    safeThis->refreshLibraryView();
                    safeThis->updateStatus("Archivo relocalizado (SyncMap y mezcla preservados).");
                }
                else
                {
                    safeThis->updateStatus("Error relocalizando: " + err);
                }
            });
        }
    });
}

void OmniTabsComponent::importScoreFile(const juce::File& file)
{
    omnitabs::SongLibraryEntry entry;
    const auto res = library.importAndAddScore(file, entry);
    if (!res.ok)
    {
        updateStatus("Error importando: " + res.errorMessage);
        return;
    }
    refreshLibraryView();
    loadSongEntry(entry);
}

void OmniTabsComponent::selectLocalAudioViaChooser()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        juce::String::fromUTF8("Seleccionar audio local autorizado (WAV, FLAC, MP3, OGG)"),
        juce::File::getSpecialLocation(juce::File::userMusicDirectory),
        "*.wav;*.flac;*.mp3;*.ogg");

    auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    activeChooser->launchAsync(flags, [this](const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (!file.existsAsFile()) return;

        juce::String err;
        if (!audioEngine.loadBackingTrackFile(file, err))
        {
            updateStatus("Error cargando audio local: " + err);
            return;
        }
        if (currentSong.has_value())
        {
            currentSong->linkedLocalAudioPath = file.getFullPathName();
            library.upsertEntry(*currentSong);
        }
        clockModeBox.setSelectedId(2, juce::dontSendNotification);
        setClockMode(omnitabs::SyncClockMode::localAudioNative);
        updateStatus("Audio local cargado en bus post-VST3 (AmpliTube activo): " + file.getFileName());
    });
}

void OmniTabsComponent::applyYouTubeUrlOrId()
{
    const auto vid = omnitabs::TabSearchProviders::extractYouTubeVideoId(youtubeUrlBox.getText());
    if (vid.isEmpty())
    {
        updateStatus(juce::String::fromUTF8("URL o ID de YouTube no válido (se requieren 11 caracteres o URL oficial)."));
        return;
    }

    if (currentSong.has_value())
    {
        currentSong->linkedYouTubeVideoId = vid;
        library.upsertEntry(*currentSong);
    }

    clockModeBox.setSelectedId(3, juce::dontSendNotification);
    setClockMode(omnitabs::SyncClockMode::youtubeIframe);
    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.loadYouTubeVideo(" + jsQuoted(vid) + ");");
    refreshQuickAudioSourceButton();
    updateStatus("YouTube IFrame oficial cargado: " + vid);
}

void OmniTabsComponent::cancelAlignmentIfRunning()
{
    alignCancelFlag.store(true, std::memory_order_relaxed);
    if (alignThread != nullptr && alignThread->joinable())
        alignThread->join();
    alignThread.reset();
    alignRunning.store(false, std::memory_order_relaxed);
}

void OmniTabsComponent::runAssistedLocalAlignment()
{
    if (alignRunning.load(std::memory_order_relaxed))
    {
        cancelAlignmentIfRunning();
        alignAudioButton.setButtonText("Alinear (DTW)");
        updateStatus(juce::String::fromUTF8("Alineación cancelada."));
        return;
    }

    // Bug fix (v0.5.0): join any previously completed std::thread before reassigning to prevent std::terminate()
    if (alignThread != nullptr && alignThread->joinable())
        alignThread->join();
    alignThread.reset();

    if (!currentSong.has_value() || currentSong->linkedLocalAudioPath.isEmpty())
    {
        updateStatus(juce::String::fromUTF8("Carga primero una canción y un archivo de audio local para alinear."));
        return;
    }

    omnitabs::AlignmentRequest req;
    req.localAudioFile = juce::File(currentSong->linkedLocalAudioPath);
    req.barCount = std::max(1, currentSong->barCount > 0 ? currentSong->barCount : 16);
    req.nominalTempoBpm = activeSyncMap.defaultTempoBpm;
    req.beatsPerBar = activeSyncMap.beatsPerBar;
    req.anchorEveryNBars = 1;

    alignCancelFlag.store(false, std::memory_order_relaxed);
    alignRunning.store(true, std::memory_order_relaxed);
    alignAudioButton.setButtonText("Cancelar DTW");
    updateStatus(juce::String::fromUTF8("Analizando transitorios de audio local fuera del hilo RT..."));

    juce::Component::SafePointer<OmniTabsComponent> safeThis(this);
    alignThread = std::make_unique<std::thread>([safeThis, req]()
    {
        const auto res = omnitabs::LocalAudioAligner::alignAudioFile(req, safeThis != nullptr ? &safeThis->alignCancelFlag : nullptr);
        juce::MessageManager::callAsync([safeThis, res]()
        {
            if (safeThis == nullptr) return;
            safeThis->alignRunning.store(false, std::memory_order_relaxed);
            safeThis->alignAudioButton.setButtonText("Alinear (DTW)");
            if (res.ok && !res.candidatePoints.empty())
            {
                juce::String err;
                if (safeThis->activeSyncMap.setPoints(res.candidatePoints, &err))
                {
                    safeThis->pushSyncMapToWeb();
                    safeThis->refreshSyncPointsLabel();
                }
            }
            safeThis->updateStatus(res.statusMessage);
        });
    });
}

void OmniTabsComponent::setClockMode(omnitabs::SyncClockMode mode)
{
    stopPlayback();
    transport.setClockMode(mode);

    juce::String modeStr = "alphaTabSynth";
    if (mode == omnitabs::SyncClockMode::localAudioNative)
    {
        modeStr = "localAudioNative";
        mixerModeBanner.setText(
            juce::String::fromUTF8("Audio Local estéreo (Post-VST3): M/S solo afecta al sintetizador. Usa 'Audio Ext' para su volumen; tu guitarra (AmpliTube) no se silencia."),
            juce::dontSendNotification);
    }
    else if (mode == omnitabs::SyncClockMode::youtubeIframe)
    {
        modeStr = "youtubeIframe";
        mixerModeBanner.setText(
            juce::String::fromUTF8("YouTube IFrame estéreo: M/S de pistas solo afecta al sintetizador MIDI, no silencia el vídeo ni tu guitarra."),
            juce::dontSendNotification);
    }
    else
    {
        mixerModeBanner.setText(
            juce::String::fromUTF8("Modo Sintetizador MIDI: Mute, Solo y Volumen por pista en vivo (sin reiniciar)."),
            juce::dontSendNotification);
    }

    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setMode(" + jsQuoted(modeStr) + ");");
    refreshQuickAudioSourceButton();
}

void OmniTabsComponent::refreshQuickAudioSourceButton()
{
    const bool hasYt = currentSong.has_value() && currentSong->linkedYouTubeVideoId.isNotEmpty();
    const auto mode = transport.getSnapshot().mode;
    const bool inYt = (mode == omnitabs::SyncClockMode::youtubeIframe);

    if (inYt)
    {
        quickAudioSourceButton.setButtonText("Audio: YouTube");
        quickAudioSourceButton.setEnabled(true);
        quickAudioSourceButton.setColour(juce::TextButton::buttonColourId, ds::color::kAccentCopper);
        quickAudioSourceButton.setColour(juce::TextButton::textColourOffId, ds::color::kBgInset);
        quickAudioSourceButton.setTooltip(juce::String::fromUTF8(
            "Reproduciendo audio original de YouTube sincronizado. Clic para volver al Sinte HQ (permite mutear pistas)."));
    }
    else if (hasYt)
    {
        quickAudioSourceButton.setButtonText("YouTube real");
        quickAudioSourceButton.setEnabled(true);
        quickAudioSourceButton.setColour(juce::TextButton::buttonColourId, ds::color::kSelection);
        quickAudioSourceButton.setColour(juce::TextButton::textColourOffId, ds::color::kTextPrimary);
        quickAudioSourceButton.setTooltip(juce::String::fromUTF8(
            "Cambiar en 1 clic al audio real de YouTube sincronizado con esta tablatura (")
            + currentSong->linkedYouTubeVideoId + ", "
            + juce::String(static_cast<int>(activeSyncMap.getPoints().size())) + " pts).");
    }
    else
    {
        quickAudioSourceButton.setButtonText("Audio: Sinte HQ");
        quickAudioSourceButton.setEnabled(false);
        quickAudioSourceButton.setColour(juce::TextButton::buttonColourId, ds::color::kBgElevated);
        quickAudioSourceButton.setColour(juce::TextButton::textColourOffId, ds::color::kTextMuted);
        quickAudioSourceButton.setTooltip(juce::String::fromUTF8(
            "Esta tablatura no tiene vídeo de YouTube vinculado. Importa desde Songsterr o añade una URL en Panel -> Sync / Rig."));
    }
}

void OmniTabsComponent::togglePlayPause()
{
    const auto snap = transport.getSnapshot();
    const bool isPlaying = (snap.state == omnitabs::TransportState::playing);

    if (snap.mode == omnitabs::SyncClockMode::alphaTabSynth || snap.mode == omnitabs::SyncClockMode::youtubeIframe)
    {
        evalJs(isPlaying
            ? "window.OmniTabsBridge && window.OmniTabsBridge.pause();"
            : "window.OmniTabsBridge && window.OmniTabsBridge.play();");
    }
    else if (snap.mode == omnitabs::SyncClockMode::localAudioNative)
    {
        const bool nextPlay = !audioEngine.getBackingTrackPlayer().getTelemetry().playing;
        audioEngine.getBackingTrackPlayer().setPlaying(nextPlay);
        transport.setState(nextPlay ? omnitabs::TransportState::playing : omnitabs::TransportState::paused);
        playPauseButton.setButtonText(nextPlay ? "Pausa" : "Play");
        if (nextPlay) startTimerHz(20);
        else stopTimer();
    }
}

void OmniTabsComponent::stopPlayback()
{
    stopTimer();
    audioEngine.getBackingTrackPlayer().setPlaying(false);
    audioEngine.getBackingTrackPlayer().seekSeconds(0.0);
    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.stop();");
    transport.setState(omnitabs::TransportState::stopped);
    playPauseButton.setButtonText("Play");
}

void OmniTabsComponent::applyLoopToEngine()
{
    omnitabs::LoopRangeBars lr;
    lr.enabled = loopToggle.getToggleState();
    lr.startBar = std::max(0, loopAEditor.getText().getIntValue() - 1);
    lr.endBar = std::max(lr.startBar, loopBEditor.getText().getIntValue() - 1);
    transport.setLoopRange(lr);

    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setLoopRangeTicks("
           + juce::String(lr.enabled ? "true" : "false") + ", "
           + juce::String(lr.startBar) + ", " + juce::String(lr.endBar) + ");");
}

void OmniTabsComponent::applySpeedToEngine(double speed)
{
    transport.setPlaybackSpeed(speed);
    const double clamped = transport.getSnapshot().playbackSpeed;
    audioEngine.getBackingTrackPlayer().setPlaybackSpeed(clamped);
    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.setSpeed(" + juce::String(clamped, 2) + ");");
}

void OmniTabsComponent::pushSyncMapToWeb()
{
    const auto json = activeSyncMap.toAlphaTabFlatSyncPointsJson();
    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.applySyncPoints(" + jsQuoted(json) + ");");
}

void OmniTabsComponent::addSyncPointAtCurrentPosition()
{
    omnitabs::SyncPoint pt;
    pt.barIndex = lastClickedBarIndex;
    pt.barPosition = lastClickedBarPosition;
    pt.barOccurrence = 0;
    pt.mediaTimeMs = std::max(0.0, lastWebMediaTimeMs);
    pt.source = omnitabs::SyncPointSource::manual;
    pt.confidence = 1.0;

    juce::String err;
    if (!activeSyncMap.upsertPoint(pt, &err))
    {
        updateStatus("SyncMap: " + err);
        return;
    }
    pushSyncMapToWeb();
    refreshSyncPointsLabel();
    updateStatus("Punto anclado: Compas " + juce::String(pt.barIndex + 1) + " -> " + formatTimeMs(pt.mediaTimeMs));
}

void OmniTabsComponent::refreshSyncPointsLabel()
{
    juce::String text;
    const auto& pts = activeSyncMap.getPoints();
    if (pts.empty())
    {
        text = juce::String::fromUTF8("Sin puntos manuales.\nHaz clic en un compás y pulsa '+ Anclar compas' o usa 'Alinear (DTW)'.");
    }
    else
    {
        for (const auto& p : pts)
        {
            text += "Bar " + juce::String(p.barIndex + 1)
                 + " -> " + juce::String(p.mediaTimeMs / 1000.0, 2) + "s"
                 + (p.source == omnitabs::SyncPointSource::assistedAligner ? " [DTW]\n" : " [Man]\n");
        }
    }
    syncPointsPreview.setText(text, false);
}

void OmniTabsComponent::updateStatus(const juce::String& msg)
{
    statusMessage = msg;
    statusLabel.setText(msg, juce::dontSendNotification);
}

bool OmniTabsComponent::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        const juce::File file(f);
        if (file.isDirectory()
            || omnitabs::ScoreImporter::isSupportedExtension(file.getFileExtension())
            || file.getFileExtension().equalsIgnoreCase(".zip"))
            return true;
    }
    return false;
}

void OmniTabsComponent::filesDropped(const juce::StringArray& files, int, int)
{
    if (files.size() == 1)
    {
        const juce::File f(files[0]);
        if (f.isDirectory())
        {
            startBackgroundBulkImport([f](omnitabs::SongLibrary& lib, const std::atomic<bool>& cancel)
            {
                return omnitabs::BulkLibraryImporter::importDirectory(lib, f, omnitabs::BulkImportMode::copyToManagedLibrary, &cancel);
            }, "carpeta arrastrada");
            return;
        }
        if (f.getFileExtension().equalsIgnoreCase(".zip"))
        {
            startBackgroundBulkImport([f](omnitabs::SongLibrary& lib, const std::atomic<bool>& cancel)
            {
                return omnitabs::BulkLibraryImporter::importZipCollection(lib, f, &cancel);
            }, "ZIP arrastrado");
            return;
        }
        if (omnitabs::ScoreImporter::isSupportedExtension(f.getFileExtension()))
        {
            importScoreFile(f);
            return;
        }
    }

    juce::Array<juce::File> batch;
    for (const auto& path : files)
        batch.add(juce::File(path));
    startBackgroundBulkImport([batch](omnitabs::SongLibrary& lib, const std::atomic<bool>& cancel)
    {
        return omnitabs::BulkLibraryImporter::importFiles(lib, batch, omnitabs::BulkImportMode::copyToManagedLibrary, &cancel);
    }, "lote arrastrado");
}

int OmniTabsComponent::getNumRows()
{
    if (activeLibraryFilter == LibraryFilter::queue)
        return static_cast<int>(filteredQueueEntries.size());
    return static_cast<int>(filteredEntries.size());
}

void OmniTabsComponent::paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    g.fillAll(rowIsSelected ? ds::color::kSelection : ((rowNumber % 2 == 0) ? ds::color::kBgPanel : ds::color::kBgElevated));
    if (rowIsSelected)
    {
        g.setColour(ds::color::kAccentCopper);
        g.fillRect(0, 0, 3, height);
    }

    if (activeLibraryFilter == LibraryFilter::queue)
    {
        if (rowNumber < 0 || rowNumber >= static_cast<int>(filteredQueueEntries.size()))
            return;
        const auto& q = filteredQueueEntries[static_cast<size_t>(rowNumber)];
        g.setColour(ds::color::kTextPrimary);
        g.setFont(ds::uiFont(12.0f, true));
        g.drawText(q.title, 8, 4, width - 16, 18, juce::Justification::centredLeft, true);

        const auto st = (q.status == omnitabs::SongQueueStatus::matchedLocal) ? "[LOCAL OK]" : "[PENDIENTE TAB]";
        g.setColour(q.status == omnitabs::SongQueueStatus::matchedLocal ? ds::color::kOkGreen : ds::color::kWarnAmber);
        g.setFont(ds::monoFont(10.0f));
        g.drawText((q.artist.isNotEmpty() ? q.artist + " | " : "") + juce::String(st),
                   8, 22, width - 16, 16, juce::Justification::centredLeft, true);
        return;
    }

    if (rowNumber < 0 || rowNumber >= static_cast<int>(filteredEntries.size()))
        return;

    const auto& e = filteredEntries[static_cast<size_t>(rowNumber)];
    g.setColour(e.missingFile ? ds::color::kErrorRed : ds::color::kTextPrimary);
    g.setFont(ds::uiFont(12.0f, true));
    const auto titleStr = (e.missingFile ? "[FALTA] " : (e.isFavorite ? "* " : ""))
                        + (e.title.isNotEmpty() ? e.title : "Sin titulo");
    g.drawText(titleStr, 8, 4, width - 16, 18, juce::Justification::centredLeft, true);

    g.setColour(ds::color::kTextMuted);
    g.setFont(ds::monoFont(10.0f));
    const auto sub = (e.artist.isNotEmpty() ? e.artist + " | " : "")
                   + e.format.toUpperCase() + " | " + juce::String(static_cast<int>(std::round(e.initialTempoBpm))) + " BPM";
    g.drawText(sub, 8, 22, width - 16, 16, juce::Justification::centredLeft, true);
}

void OmniTabsComponent::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    if (activeLibraryFilter == LibraryFilter::queue)
    {
        if (row >= 0 && row < static_cast<int>(filteredQueueEntries.size()))
        {
            const auto& q = filteredQueueEntries[static_cast<size_t>(row)];
            if (q.status == omnitabs::SongQueueStatus::matchedLocal && q.linkedLocalSongId.isNotEmpty())
            {
                if (auto found = library.findById(q.linkedLocalSongId))
                    loadSongEntry(*found);
            }
            else if (q.externalUrl.isNotEmpty())
            {
                juce::URL(q.externalUrl).launchInDefaultBrowser();
            }
        }
        return;
    }

    if (row >= 0 && row < static_cast<int>(filteredEntries.size()))
        loadSongEntry(filteredEntries[static_cast<size_t>(row)]);
}

void OmniTabsComponent::listBoxItemDoubleClicked(int row, const juce::MouseEvent& e)
{
    listBoxItemClicked(row, e);
}

void OmniTabsComponent::paint(juce::Graphics& g)
{
    g.fillAll(ds::color::kBgMain);

    if (webView == nullptr)
    {
        auto area = getLocalBounds();
        area.removeFromTop(42);
        area.removeFromBottom(48);
        area.removeFromLeft(248);
        if (showRightPanel && getWidth() > 960)
            area.removeFromRight(302);
        auto stage = area.reduced(10);

        g.setColour(ds::color::kBgPanel);
        g.fillRoundedRectangle(stage.toFloat(), 4.0f);
        g.setColour(ds::color::kBorderSubtle);
        g.drawRoundedRectangle(stage.toFloat(), 4.0f, 1.0f);

        g.setColour(ds::color::kAccentCopper);
        g.setFont(ds::uiFont(16.0f, true));
        g.drawText(juce::String::fromUTF8("OmniTabs — Motor interactivo alphaTab 1.9.0 (WebView2 diferido)"),
                   stage.reduced(24).removeFromTop(38), juce::Justification::centredLeft);

        g.setColour(ds::color::kTextSecondary);
        g.setFont(ds::uiFont(12.5f));
        g.drawFittedText(
            juce::String::fromUTF8("• Banco SoundFont MIT integrado: MS Basic (48.9 MB, 2194 muestras) + FluidR3Mono (22.6 MB) + Sonivox ligero + importación SF2/SF3 local.\n"
                                   "• Mezclador real por pista (Mute / Solo / Multi-Solo / Volumen 0-150%) sin reiniciar reproducción ni perder sincronización.\n"
                                   "• Biblioteca masiva: importa archivos, carpetas recursivas, colecciones ZIP, manifiestos JSON/CSV y colas de listas.\n"
                                   "• Audio local post-VST3 (coexiste con AmpliTube 5) + YouTube IFrame oficial + SyncMap editable."),
            stage.reduced(24).withTrimmedTop(46), juce::Justification::topLeft, 10);
    }
}

void OmniTabsComponent::resized()
{
    auto area = getLocalBounds();

    // 1. Top bar (42 px)
    auto topBar = area.removeFromTop(42).reduced(8, 6);
    searchBox.setBounds(topBar.removeFromLeft(190));
    topBar.removeFromLeft(6);
    loadDemoButton.setBounds(topBar.removeFromLeft(70));
    topBar.removeFromLeft(4);
    loadQuartetButton.setBounds(topBar.removeFromLeft(70));
    topBar.removeFromLeft(4);
    songsterrSearchButton.setBounds(topBar.removeFromLeft(88));
    topBar.removeFromLeft(8);

    toggleRightPanelButton.setBounds(topBar.removeFromRight(62));
    topBar.removeFromRight(6);
    zoomInButton.setBounds(topBar.removeFromRight(26));
    zoomLabel.setBounds(topBar.removeFromRight(40));
    zoomOutButton.setBounds(topBar.removeFromRight(26));
    topBar.removeFromRight(6);
    themeToggleButton.setBounds(topBar.removeFromRight(62));
    topBar.removeFromRight(6);
    layoutToggleButton.setBounds(topBar.removeFromRight(72));
    topBar.removeFromRight(6);
    trackBox.setBounds(topBar);

    // 5. Bottom transport strip (48 px)
    auto botBar = area.removeFromBottom(48).reduced(8, 8);
    playPauseButton.setBounds(botBar.removeFromLeft(58));
    botBar.removeFromLeft(5);
    stopButton.setBounds(botBar.removeFromLeft(50));
    botBar.removeFromLeft(6);
    quickAudioSourceButton.setBounds(botBar.removeFromLeft(110));
    botBar.removeFromLeft(8);
    speedLabel.setBounds(botBar.removeFromLeft(28));
    speedSlider.setBounds(botBar.removeFromLeft(114));
    botBar.removeFromLeft(8);
    loopToggle.setBounds(botBar.removeFromLeft(78));
    loopALabel.setBounds(botBar.removeFromLeft(16));
    loopAEditor.setBounds(botBar.removeFromLeft(34));
    botBar.removeFromLeft(4);
    loopBLabel.setBounds(botBar.removeFromLeft(16));
    loopBEditor.setBounds(botBar.removeFromLeft(34));
    botBar.removeFromLeft(6);
    speedTrainerToggle.setBounds(botBar.removeFromLeft(102));
    botBar.removeFromLeft(8);
    timeReadoutLabel.setBounds(botBar.removeFromLeft(126));
    botBar.removeFromLeft(6);
    statusLabel.setBounds(botBar);

    // 2. Left library sidebar (248 px)
    auto leftBar = area.removeFromLeft(248).reduced(8, 6);
    libraryHeaderLabel.setBounds(leftBar.removeFromTop(18));
    leftBar.removeFromTop(4);

    auto impRow1 = leftBar.removeFromTop(24);
    importFilesButton.setBounds(impRow1.removeFromLeft(impRow1.getWidth() / 2 - 2));
    impRow1.removeFromLeft(4);
    importFolderButton.setBounds(impRow1);
    leftBar.removeFromTop(4);
    auto impRow2 = leftBar.removeFromTop(24);
    importZipButton.setBounds(impRow2.removeFromLeft(impRow2.getWidth() / 2 - 2));
    impRow2.removeFromLeft(4);
    moreLibraryButton.setBounds(impRow2);
    leftBar.removeFromTop(6);

    auto filterRow = leftBar.removeFromTop(22);
    const int fw = (filterRow.getWidth() - 9) / 4;
    filterAllBtn.setBounds(filterRow.removeFromLeft(fw)); filterRow.removeFromLeft(3);
    filterFavBtn.setBounds(filterRow.removeFromLeft(fw)); filterRow.removeFromLeft(3);
    filterQueueBtn.setBounds(filterRow.removeFromLeft(fw)); filterRow.removeFromLeft(3);
    filterMissingBtn.setBounds(filterRow);
    leftBar.removeFromTop(6);

    auto extArea = leftBar.removeFromBottom(80);
    externalLinksHeader.setBounds(extArea.removeFromTop(16));
    extArea.removeFromTop(4);
    auto extRow1 = extArea.removeFromTop(26);
    songsterrLinkButton.setBounds(extRow1.removeFromLeft(extRow1.getWidth() / 2 - 2));
    extRow1.removeFromLeft(4);
    ugLinkButton.setBounds(extRow1);
    extArea.removeFromTop(4);
    youtubeSearchLinkButton.setBounds(extArea.removeFromTop(26));

    leftBar.removeFromBottom(6);
    auto libActions = leftBar.removeFromBottom(24);
    favSongButton.setBounds(libActions.removeFromLeft(libActions.getWidth() / 2 - 2));
    libActions.removeFromLeft(4);
    removeSongButton.setBounds(libActions);
    leftBar.removeFromBottom(6);
    libraryListBox.setBounds(leftBar);

    // 4. Right contextual panel (302 px, 3 tabs: Mezclador | Sonido SF3 | Sync / Rig)
    const bool rightVisible = showRightPanel && (getWidth() > 960);
    const bool showMixer = rightVisible && activeRightTab == RightPanelTab::mixer;
    const bool showSound = rightVisible && activeRightTab == RightPanelTab::soundfont;
    const bool showSync  = rightVisible && activeRightTab == RightPanelTab::sync;

    rightTabMixerBtn.setVisible(rightVisible);
    rightTabSoundBtn.setVisible(rightVisible);
    rightTabSyncBtn.setVisible(rightVisible);

    for (auto* c : std::initializer_list<juce::Component*>{
             &mixerModeBanner, &masterSynthVolLabel, &masterSynthVolSlider,
             &externalVolLabel, &externalVolSlider, &mixNoLeadBtn, &mixSoloAccompBtn,
             &mixMuteAllBtn, &mixRestoreBtn, &mixerViewport })
        c->setVisible(showMixer);

    for (auto* c : std::initializer_list<juce::Component*>{
             &sfHeaderLabel, &soundFontBox, &importSfButton, &fallbackSfButton, &sfDiagnosticsBox })
        c->setVisible(showSound);

    for (auto* c : std::initializer_list<juce::Component*>{
             &sourceHeaderLabel, &clockModeBox, &loadLocalAudioButton, &alignAudioButton,
             &youtubeUrlBox, &loadYouTubeButton, &syncHeaderLabel, &addSyncPointButton,
             &undoSyncButton, &redoSyncButton, &saveSyncButton, &leadInLabel, &leadInSlider,
             &syncPointsPreview, &rigAssocHeaderLabel, &linkedSceneBox, &loadLinkedSceneButton })
        c->setVisible(showSync);

    if (rightVisible)
    {
        auto rightBar = area.removeFromRight(302).reduced(8, 6);
        auto tabRow = rightBar.removeFromTop(26);
        const int tw = (tabRow.getWidth() - 6) / 3;
        rightTabMixerBtn.setBounds(tabRow.removeFromLeft(tw)); tabRow.removeFromLeft(3);
        rightTabSoundBtn.setBounds(tabRow.removeFromLeft(tw)); tabRow.removeFromLeft(3);
        rightTabSyncBtn.setBounds(tabRow);
        rightBar.removeFromTop(8);

        if (showMixer)
        {
            mixerModeBanner.setBounds(rightBar.removeFromTop(38));
            rightBar.removeFromTop(4);

            auto mRow = rightBar.removeFromTop(24);
            masterSynthVolLabel.setBounds(mRow.removeFromLeft(78));
            masterSynthVolSlider.setBounds(mRow);
            rightBar.removeFromTop(4);

            auto eRow = rightBar.removeFromTop(24);
            externalVolLabel.setBounds(eRow.removeFromLeft(78));
            externalVolSlider.setBounds(eRow);
            rightBar.removeFromTop(8);

            auto pRow1 = rightBar.removeFromTop(24);
            mixNoLeadBtn.setBounds(pRow1.removeFromLeft(pRow1.getWidth() / 2 - 2));
            pRow1.removeFromLeft(4);
            mixSoloAccompBtn.setBounds(pRow1);
            rightBar.removeFromTop(4);

            auto pRow2 = rightBar.removeFromTop(24);
            mixMuteAllBtn.setBounds(pRow2.removeFromLeft(pRow2.getWidth() / 2 - 2));
            pRow2.removeFromLeft(4);
            mixRestoreBtn.setBounds(pRow2);
            rightBar.removeFromTop(8);

            mixerViewport.setBounds(rightBar);
            rebuildMixerRows();
        }
        else if (showSound)
        {
            sfHeaderLabel.setBounds(rightBar.removeFromTop(18));
            rightBar.removeFromTop(6);
            soundFontBox.setBounds(rightBar.removeFromTop(28));
            rightBar.removeFromTop(6);
            auto sfBtns = rightBar.removeFromTop(26);
            importSfButton.setBounds(sfBtns.removeFromLeft(sfBtns.getWidth() - 96));
            sfBtns.removeFromLeft(4);
            fallbackSfButton.setBounds(sfBtns);
            rightBar.removeFromTop(10);
            sfDiagnosticsBox.setBounds(rightBar);
        }
        else if (showSync)
        {
            sourceHeaderLabel.setBounds(rightBar.removeFromTop(18));
            rightBar.removeFromTop(4);
            clockModeBox.setBounds(rightBar.removeFromTop(26));
            rightBar.removeFromTop(6);
            auto audioRow = rightBar.removeFromTop(26);
            loadLocalAudioButton.setBounds(audioRow.removeFromLeft(audioRow.getWidth() - 96));
            audioRow.removeFromLeft(4);
            alignAudioButton.setBounds(audioRow);
            rightBar.removeFromTop(6);
            auto ytRow = rightBar.removeFromTop(26);
            youtubeUrlBox.setBounds(ytRow.removeFromLeft(ytRow.getWidth() - 102));
            ytRow.removeFromLeft(4);
            loadYouTubeButton.setBounds(ytRow);
            rightBar.removeFromTop(12);

            auto rigArea = rightBar.removeFromBottom(80);
            rigAssocHeaderLabel.setBounds(rigArea.removeFromTop(18));
            rigArea.removeFromTop(4);
            linkedSceneBox.setBounds(rigArea.removeFromTop(26));
            rigArea.removeFromTop(4);
            loadLinkedSceneButton.setBounds(rigArea.removeFromTop(26));
            rightBar.removeFromBottom(8);

            syncHeaderLabel.setBounds(rightBar.removeFromTop(18));
            rightBar.removeFromTop(4);
            auto syncBtns = rightBar.removeFromTop(26);
            addSyncPointButton.setBounds(syncBtns.removeFromLeft(116));
            syncBtns.removeFromLeft(4);
            undoSyncButton.setBounds(syncBtns.removeFromLeft(50));
            syncBtns.removeFromLeft(4);
            redoSyncButton.setBounds(syncBtns.removeFromLeft(50));
            rightBar.removeFromTop(4);
            saveSyncButton.setBounds(rightBar.removeFromTop(24));
            rightBar.removeFromTop(6);
            auto leadRow = rightBar.removeFromTop(24);
            leadInLabel.setBounds(leadRow.removeFromLeft(76));
            leadInSlider.setBounds(leadRow);
            rightBar.removeFromTop(6);
            syncPointsPreview.setBounds(rightBar);
        }
    }

    // 3. Center WebView2 alphaTab stage
    if (webView != nullptr)
        webView->setBounds(area.reduced(4));
}

void OmniTabsComponent::openSongsterrSearchWindow()
{
    if (songsterrWindow == nullptr)
    {
        songsterrWindow = std::make_unique<SongsterrSearchWindow>();
        auto& content = songsterrWindow->getSearchContent();
        content.isSongCachedFn = [this](int64_t songId)
        {
            return library.findBySongsterrId(songId).has_value();
        };
        content.onSearchRequested = [this](const juce::String& q)
        {
            startSongsterrSearch(q);
        };
        content.onImportRequested = [this](int64_t songId, bool forceRefresh, int preferredTrackIdx)
        {
            startSongsterrImport(songId, forceRefresh, preferredTrackIdx);
        };
        content.onCancelRequested = [this]
        {
            cancelSongsterrIfRunning();
            if (songsterrWindow != nullptr)
                songsterrWindow->getSearchContent().setBusy(false, juce::String::fromUTF8("Operación cancelada."));
            updateStatus(juce::String::fromUTF8("Operación Songsterr cancelada."));
        };
    }

    auto& content = songsterrWindow->getSearchContent();
    if (searchBox.getText().trim().isNotEmpty())
        content.setQueryText(searchBox.getText().trim());
    content.refreshCacheBadges();

    songsterrWindow->setVisible(true);
    songsterrWindow->toFront(true);
}

void OmniTabsComponent::cancelSongsterrIfRunning()
{
    songsterrCancelFlag.store(true, std::memory_order_relaxed);
    if (songsterrThread != nullptr && songsterrThread->joinable())
        songsterrThread->join();
    songsterrThread.reset();
    songsterrRunning.store(false, std::memory_order_relaxed);
}

void OmniTabsComponent::startSongsterrSearch(const juce::String& query)
{
    const auto trimmed = query.trim();
    if (trimmed.isEmpty())
        return;

    const auto normKey = trimmed.toLowerCase();
    const auto nowMs = juce::Time::currentTimeMillis();
    constexpr juce::int64 kCacheTtlMs = 5 * 60 * 1000;
    for (const auto& entry : songsterrSearchCache)
    {
        if (entry.normalizedQuery == normKey && (nowMs - entry.timestampMs) <= kCacheTtlMs)
        {
            if (songsterrWindow != nullptr)
            {
                auto& content = songsterrWindow->getSearchContent();
                content.setResults(entry.results);
                content.setBusy(false, juce::String(static_cast<int>(entry.results.size()))
                                           + juce::String::fromUTF8(" resultados (caché instantánea, 0 HTTP)."));
            }
            updateStatus(juce::String::fromUTF8("Songsterr (caché): ")
                         + juce::String(static_cast<int>(entry.results.size())) + " resultados.");
            return;
        }
    }

    cancelSongsterrIfRunning();
    if (songsterrHttpClient == nullptr)
        songsterrHttpClient = std::make_unique<omnitabs::WinHttpSongsterrClient>();

    songsterrCancelFlag.store(false, std::memory_order_relaxed);
    songsterrRunning.store(true, std::memory_order_relaxed);

    if (songsterrWindow != nullptr)
        songsterrWindow->getSearchContent().setBusy(true, juce::String::fromUTF8("Buscando en Songsterr..."));
    updateStatus(juce::String::fromUTF8("Buscando en Songsterr: ") + trimmed + "...");

    auto* httpPtr = songsterrHttpClient.get();
    juce::Component::SafePointer<OmniTabsComponent> safeThis(this);
    songsterrThread = std::make_unique<std::thread>([safeThis, trimmed, normKey, httpPtr]()
    {
        omnitabs::SongsterrClient client(*httpPtr);
        std::atomic<bool> fallbackCancel { true };
        const std::atomic<bool>& cancelRef = (safeThis != nullptr) ? safeThis->songsterrCancelFlag : fallbackCancel;

        juce::String err;
        auto results = client.searchSongs(trimmed, 25, &err, &cancelRef);

        juce::MessageManager::callAsync([safeThis, normKey, results = std::move(results), err]() mutable
        {
            if (safeThis == nullptr)
                return;

            safeThis->songsterrRunning.store(false, std::memory_order_relaxed);
            if (err == "CANCELLED")
                return;

            if (err.isEmpty() && !results.empty())
            {
                auto& cache = safeThis->songsterrSearchCache;
                cache.erase(std::remove_if(cache.begin(), cache.end(),
                                           [&](const SongsterrSearchCacheEntry& e) { return e.normalizedQuery == normKey; }),
                            cache.end());
                cache.push_back(SongsterrSearchCacheEntry { normKey, results, juce::Time::currentTimeMillis() });
                if (cache.size() > 16)
                    cache.erase(cache.begin());
            }

            if (safeThis->songsterrWindow != nullptr)
            {
                auto& content = safeThis->songsterrWindow->getSearchContent();
                content.setResults(results);
                if (err.isNotEmpty() && results.empty())
                {
                    content.setBusy(false, juce::String::fromUTF8("Error buscando en Songsterr: ") + err
                                               + juce::String::fromUTF8(". Usa 'Abrir en navegador'."));
                }
                else if (results.empty())
                {
                    content.setBusy(false, juce::String::fromUTF8("Sin resultados en Songsterr para esa búsqueda."));
                }
                else
                {
                    content.setBusy(false, juce::String(static_cast<int>(results.size()))
                                               + juce::String::fromUTF8(" resultados encontrados. Elige pista inicial y pulsa 'Importar y abrir'."));
                }
            }

            safeThis->updateStatus(err.isNotEmpty() && results.empty()
                                       ? (juce::String::fromUTF8("Songsterr: ") + err)
                                       : (juce::String::fromUTF8("Songsterr: ") + juce::String(static_cast<int>(results.size())) + " resultados."));
        });
    });
}

void OmniTabsComponent::startSongsterrImport(int64_t songId, bool forceRefresh, int preferredTrackIndex)
{
    if (songId <= 0)
        return;

    // 0-HTTP local cache hit in SongLibrary v2 unless forceRefresh is explicitly requested
    if (!forceRefresh)
    {
        if (auto cached = library.findBySongsterrId(songId))
        {
            if (preferredTrackIndex >= 0 && cached->preferredTrackIndex != preferredTrackIndex)
            {
                cached->preferredTrackIndex = preferredTrackIndex;
                (void) library.upsertEntry(*cached, true);
            }
            loadSongEntry(*cached);
            if (songsterrWindow != nullptr)
                songsterrWindow->setVisible(false);
            updateStatus(juce::String::fromUTF8("Abierta desde tu biblioteca local (0 peticiones HTTP): ")
                         + cached->artist + " - " + cached->title);
            return;
        }
    }

    cancelSongsterrIfRunning();
    if (songsterrHttpClient == nullptr)
        songsterrHttpClient = std::make_unique<omnitabs::WinHttpSongsterrClient>();

    songsterrCancelFlag.store(false, std::memory_order_relaxed);
    songsterrRunning.store(true, std::memory_order_relaxed);

    if (songsterrWindow != nullptr)
        songsterrWindow->getSearchContent().setBusy(true, juce::String::fromUTF8("Descargando metadatos y pistas en paralelo..."));
    updateStatus(juce::String::fromUTF8("Descargando canción Songsterr #") + juce::String(songId) + "...");

    auto* httpPtr = songsterrHttpClient.get();
    juce::Component::SafePointer<OmniTabsComponent> safeThis(this);
    songsterrThread = std::make_unique<std::thread>([safeThis, songId, forceRefresh, preferredTrackIndex, httpPtr]()
    {
        omnitabs::SongsterrClient client(*httpPtr);
        std::atomic<bool> fallbackCancel { true };
        const std::atomic<bool>& cancelRef = (safeThis != nullptr) ? safeThis->songsterrCancelFlag : fallbackCancel;

        auto onProgress = [safeThis](int /*completed*/, int /*total*/, const juce::String& stage)
        {
            juce::MessageManager::callAsync([safeThis, stage]()
            {
                if (safeThis == nullptr)
                    return;
                if (safeThis->songsterrWindow != nullptr)
                    safeThis->songsterrWindow->getSearchContent().setStatus(stage);
                safeThis->updateStatus("Songsterr: " + stage);
            });
        };

        auto res = client.fetchSongBundle(songId, &cancelRef, onProgress);
        std::string payloadUtf8;
        if (res.ok)
            payloadUtf8 = omnitabs::SongsterrClient::buildWebConversionPayloadJson(res).toStdString();

        juce::MessageManager::callAsync([safeThis, forceRefresh, preferredTrackIndex, res = std::move(res), payloadUtf8 = std::move(payloadUtf8)]() mutable
        {
            if (safeThis == nullptr)
                return;

            safeThis->songsterrRunning.store(false, std::memory_order_relaxed);
            if (res.cancelled)
                return;

            if (!res.ok)
            {
                const auto msg = res.errorMessage.isNotEmpty() ? res.errorMessage : res.errorCode;
                if (safeThis->songsterrWindow != nullptr)
                {
                    safeThis->songsterrWindow->getSearchContent().setStatus(msg, res.fallbackUrl);
                    safeThis->songsterrWindow->getSearchContent().setBusy(false, msg);
                }
                safeThis->updateStatus("Songsterr: " + msg);
                return;
            }

            {
                std::lock_guard<std::mutex> lock(safeThis->pendingSongsterrMutex);
                safeThis->pendingSongsterrPayloadJson = std::move(payloadUtf8);
                safeThis->pendingSongsterrResult = std::move(res);
                safeThis->pendingSongsterrPreferredTrack = preferredTrackIndex;
                safeThis->pendingSongsterrForceRefresh = forceRefresh;
                ++safeThis->pendingSongsterrRequestId;
            }

            if (safeThis->songsterrWindow != nullptr)
                safeThis->songsterrWindow->getSearchContent().setBusy(true, juce::String::fromUTF8("Convirtiendo pistas a .gp con alphaTab..."));
            safeThis->updateStatus(juce::String::fromUTF8("Convirtiendo tablatura Songsterr a .gp..."));

            safeThis->ensureWebViewCreated();
            if (safeThis->webPageReady && safeThis->webView != nullptr)
            {
                safeThis->triggerPendingSongsterrConversion();
            }
            else
            {
                safeThis->pendingSongsterrConvert = true;
            }
        });
    });
}

void OmniTabsComponent::triggerPendingSongsterrConversion()
{
    pendingSongsterrConvert = false;
    uint64_t reqId = 0;
    {
        std::lock_guard<std::mutex> lock(pendingSongsterrMutex);
        if (pendingSongsterrPayloadJson.empty())
            return;
        reqId = pendingSongsterrRequestId;
    }

    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.convertSongsterrBundleUrl('./__songsterr_pending_bundle?v="
           + juce::String(reqId) + "', " + juce::String(reqId) + ");");
}

void OmniTabsComponent::handleSongsterrConvertedEvent(const juce::DynamicObject& obj)
{
    const uint64_t reqId = static_cast<uint64_t>(static_cast<juce::int64>(obj.getProperty("requestId")));
    const bool ok = static_cast<bool>(obj.getProperty("ok"));

    std::optional<omnitabs::SongsterrFetchResult> bundle;
    int chosenPreferredTrack = -1;
    bool wasForceRefresh = false;
    {
        std::lock_guard<std::mutex> lock(pendingSongsterrMutex);
        if (reqId != pendingSongsterrRequestId || !pendingSongsterrResult.has_value())
            return;
        bundle = std::move(pendingSongsterrResult);
        chosenPreferredTrack = pendingSongsterrPreferredTrack;
        wasForceRefresh = pendingSongsterrForceRefresh;
        pendingSongsterrResult.reset();
        pendingSongsterrPayloadJson.clear();
        pendingSongsterrPreferredTrack = -1;
        pendingSongsterrForceRefresh = false;
    }

    if (!ok)
    {
        const auto err = obj.getProperty("error").toString();
        const auto msg = juce::String::fromUTF8("Error convirtiendo tablatura a .gp: ") + err;
        if (songsterrWindow != nullptr)
            songsterrWindow->getSearchContent().setBusy(false, msg);
        updateStatus(msg);
        return;
    }

    const auto gpBase64 = obj.getProperty("gpBase64").toString();
    juce::MemoryOutputStream decoded;
    if (gpBase64.isEmpty() || !juce::Base64::convertFromBase64(decoded, gpBase64) || decoded.getDataSize() == 0)
    {
        const auto msg = juce::String::fromUTF8("Error decodificando archivo .gp generado desde Songsterr.");
        if (songsterrWindow != nullptr)
            songsterrWindow->getSearchContent().setBusy(false, msg);
        updateStatus(msg);
        return;
    }

    (void) appPaths.ensureUserDirectoriesExist();
    const auto tmpFile = appPaths.getOmniTabsDir().getChildFile(
        "tmp_songsterr_" + juce::String(bundle->songId) + "_" + juce::String(reqId) + ".gp");
    if (!tmpFile.replaceWithData(decoded.getData(), decoded.getDataSize()))
    {
        const auto msg = juce::String::fromUTF8("No se pudo escribir archivo temporal .gp en disco.");
        if (songsterrWindow != nullptr)
            songsterrWindow->getSearchContent().setBusy(false, msg);
        updateStatus(msg);
        return;
    }

    const auto existingSongsterr = library.findBySongsterrId(bundle->songId);

    omnitabs::SongLibraryEntry entry;
    const auto importRes = library.importAndAddScore(tmpFile, entry, false);
    (void) tmpFile.deleteFile();

    if (!importRes.ok)
    {
        const auto msg = juce::String::fromUTF8("El .gp generado no superó la validación de SongLibrary: ") + importRes.errorMessage;
        if (songsterrWindow != nullptr)
            songsterrWindow->getSearchContent().setBusy(false, msg);
        updateStatus(msg);
        return;
    }

    if (bundle->title.isNotEmpty())
        entry.title = bundle->title;
    if (bundle->artist.isNotEmpty())
        entry.artist = bundle->artist;
    entry.origin = "songsterr";
    entry.originalSourcePath = "songsterr://" + juce::String(bundle->songId) + "/" + bundle->revisionId;
    entry.preferredTrackIndex = (chosenPreferredTrack >= 0)
        ? chosenPreferredTrack
        : omnitabs::SongsterrClient::pickBestGuitarTrackIndex(bundle->tracks, bundle->defaultTrack);
    entry.variantGroupKey = omnitabs::SongLibrary::computeVariantGroupKey(entry.artist, entry.title);
    entry.licenseInfo = "Songsterr (importacion personal local)";

    if (existingSongsterr.has_value())
    {
        entry.isFavorite = existingSongsterr->isFavorite;
        entry.linkedSceneId = existingSongsterr->linkedSceneId;
        entry.linkedGuitarProfileId = existingSongsterr->linkedGuitarProfileId;
        entry.notes = existingSongsterr->notes;
        entry.preferredSpeed = existingSongsterr->preferredSpeed;
        if (wasForceRefresh && existingSongsterr->id != entry.id)
            (void) library.removeEntry(existingSongsterr->id, true);
    }

    const int barCount = static_cast<int>(obj.getProperty("barCount"));
    const double tempo = static_cast<double>(obj.getProperty("tempo"));
    if (barCount > 0)
        entry.barCount = barCount;
    if (tempo >= 20.0 && tempo <= 400.0)
        entry.initialTempoBpm = tempo;

    juce::String ytVideoId;
    omnitabs::SyncMap importedSync;
    const auto vpJson = juce::String::fromUTF8(bundle->videoPointsJson.data(), static_cast<int>(bundle->videoPointsJson.size()));
    const auto metaJson = juce::String::fromUTF8(bundle->metaJson.data(), static_cast<int>(bundle->metaJson.size()));
    const bool hasVideoSync = omnitabs::SongsterrClient::parseVideoPointsToSyncMap(
        vpJson, metaJson, entry.id, entry.initialTempoBpm, ytVideoId, importedSync);

    if (ytVideoId.isNotEmpty())
        entry.linkedYouTubeVideoId = ytVideoId;
    if (!importedSync.isEmpty())
        (void) library.saveSyncMap(importedSync);

    (void) library.upsertEntry(entry, true);
    refreshLibraryView();
    loadSongEntry(entry);

    if (songsterrWindow != nullptr)
    {
        songsterrWindow->getSearchContent().refreshCacheBadges();
        songsterrWindow->getSearchContent().setBusy(false, juce::String::fromUTF8("Importada correctamente."));
        songsterrWindow->setVisible(false);
    }

    const auto syncNote = !importedSync.isEmpty()
                              ? (juce::String::fromUTF8(" | Sync YouTube listo (") + juce::String(static_cast<int>(importedSync.getPoints().size())) + " pts)")
                              : (hasVideoSync ? juce::String::fromUTF8(" | YouTube vinculado") : juce::String());
    updateStatus(juce::String::fromUTF8("Importada desde Songsterr: ")
                 + entry.artist + " - " + entry.title
                 + " (" + juce::String(static_cast<int>(bundle->tracks.size())) + " pistas)" + syncNote);
}

} // namespace omnitube::ui
