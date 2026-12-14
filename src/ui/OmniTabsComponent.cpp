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
            queryBox.onReturnKey = [this]
            {
                if (onSearchRequested && queryBox.getText().trim().isNotEmpty())
                    onSearchRequested(queryBox.getText().trim());
            };
            addAndMakeVisible(queryBox);

            searchBtn.setButtonText("Buscar");
            searchBtn.onClick = [this]
            {
                if (onSearchRequested && queryBox.getText().trim().isNotEmpty())
                    onSearchRequested(queryBox.getText().trim());
            };
            addAndMakeVisible(searchBtn);

            cancelBtn.setButtonText("Cancelar");
            cancelBtn.setEnabled(false);
            cancelBtn.onClick = [this]
            {
                if (onCancelRequested)
                    onCancelRequested();
            };
            addAndMakeVisible(cancelBtn);

            resultsList.setModel(this);
            resultsList.setRowHeight(46);
            resultsList.setColour(juce::ListBox::backgroundColourId, ds::color::kBgPanel);
            resultsList.setColour(juce::ListBox::outlineColourId, ds::color::kBorderSubtle);
            resultsList.setOutlineThickness(1);
            addAndMakeVisible(resultsList);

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
        }

        void setBusy(bool busy, const juce::String& msg)
        {
            isBusy = busy;
            searchBtn.setEnabled(!busy);
            cancelBtn.setEnabled(busy);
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
            results = std::move(newResults);
            resultsList.updateContent();
            if (!results.empty())
                resultsList.selectRow(0);
            resultsList.repaint();
            updateActionButtons();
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
            headerLabel.setBounds(r.removeFromTop(20));
            r.removeFromTop(6);

            auto searchRow = r.removeFromTop(28);
            cancelBtn.setBounds(searchRow.removeFromRight(80));
            searchRow.removeFromRight(6);
            searchBtn.setBounds(searchRow.removeFromRight(76));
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

            resultsList.setBounds(r);
        }

        std::function<void(const juce::String&)> onSearchRequested;
        std::function<void(int64_t, bool)> onImportRequested;
        std::function<void()> onCancelRequested;
        std::function<bool(int64_t)> isSongCachedFn;

    private:
        void triggerSelectedImport(bool forceRefresh)
        {
            if (isBusy)
                return;
            const int row = resultsList.getSelectedRow();
            if (row >= 0 && row < static_cast<int>(results.size()) && onImportRequested)
                onImportRequested(results[static_cast<size_t>(row)].songId, forceRefresh);
        }

        void updateActionButtons()
        {
            const int row = resultsList.getSelectedRow();
            const bool valid = (row >= 0 && row < static_cast<int>(results.size()));
            const bool cached = valid && isSongCachedFn && isSongCachedFn(results[static_cast<size_t>(row)].songId);
            importBtn.setButtonText(cached ? "Abrir desde biblioteca" : "Importar y abrir");
            importBtn.setEnabled(!isBusy && valid);
            refreshBtn.setEnabled(!isBusy && valid && cached);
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

            auto area = juce::Rectangle<int>(0, 0, width, height).reduced(8, 4);
            auto top = area.removeFromTop(20);

            g.setColour(ds::color::kTextPrimary);
            g.setFont(ds::uiFont(13.0f, true));
            const auto titleLine = (item.artist.isNotEmpty() ? (item.artist + juce::String::fromUTF8(" — ")) : juce::String())
                                   + item.title;
            g.drawText(titleLine, top, juce::Justification::centredLeft, true);

            juce::String meta = "ID " + juce::String(item.songId)
                                + "  |  " + juce::String(static_cast<int>(item.tracks.size())) + " pistas";
            if (cached)
                meta += "  |  [En biblioteca]";
            else if (!item.hasPlayer)
                meta += "  |  [Sin tab interactiva]";

            g.setColour(cached ? ds::color::kAccentCopper : ds::color::kTextMuted);
            g.setFont(ds::monoFont(10.5f));
            g.drawText(meta, area, juce::Justification::centredLeft, true);
        }

        void selectedRowsChanged(int) override { updateActionButtons(); }

        void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override
        {
            if (row >= 0 && row < static_cast<int>(results.size()))
                triggerSelectedImport(false);
        }

        bool isBusy = false;
        juce::String lastFallbackUrl;
        std::vector<omnitabs::SongsterrSearchResult> results;

        juce::Label headerLabel;
        juce::TextEditor queryBox;
        juce::TextButton searchBtn;
        juce::TextButton cancelBtn;
        juce::ListBox resultsList;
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
      soundFontManager(paths, locateOmniTabsAssetsDir()),
      stemSetManager(paths)
{
    library.load();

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

    rightTabSoundBtn.setButtonText("Sonido SF3");
    rightTabSoundBtn.onClick = [this] { setRightPanelTab(RightPanelTab::soundfont); };
    addAndMakeVisible(rightTabSoundBtn);

    rightTabSyncBtn.setButtonText("Sync");
    rightTabSyncBtn.onClick = [this] { setRightPanelTab(RightPanelTab::sync); };
    addAndMakeVisible(rightTabSyncBtn);

    rightTabAutoBtn.setButtonText("Escenas");
    rightTabAutoBtn.setTooltip(juce::String::fromUTF8("Automatización opt-in de escenas AmpliTube por canción y compás"));
    rightTabAutoBtn.onClick = [this] { setRightPanelTab(RightPanelTab::automation); };
    addAndMakeVisible(rightTabAutoBtn);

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
        playThisTrackBtn.setButtonText("Tocar esta pista");
        updateStatus(res.summary);
        rebuildMixerRows();
        pushFullMixToWebAndSave();
    };
    addAndMakeVisible(mixRestoreBtn);

    playThisTrackBtn.setButtonText("Tocar esta pista");
    playThisTrackBtn.setTooltip(juce::String::fromUTF8("Silencia solo la pista seleccionada para tocar encima con AmpliTube (reversible)"));
    playThisTrackBtn.onClick = [this]
    {
        if (transport.getSnapshot().mode != omnitabs::SyncClockMode::alphaTabSynth)
        {
            updateStatus(juce::String::fromUTF8("«Tocar esta pista» solo aplica en modo Sintetizador MIDI (audio estéreo/YouTube no separa pistas)."));
            return;
        }
        if (mixerModel.isPlayThisTrackActive())
        {
            const auto res = mixerModel.restorePrePlayMix();
            playThisTrackBtn.setButtonText("Tocar esta pista");
            updateStatus(res.summary);
        }
        else
        {
            const int selIdx = std::max(0, trackBox.getSelectedItemIndex());
            const auto res = mixerModel.playThisTrack(selIdx);
            if (res.applied)
                playThisTrackBtn.setButtonText("Restaurar mezcla");
            updateStatus(res.summary);
        }
        rebuildMixerRows();
        pushFullMixToWebAndSave();
    };
    addAndMakeVisible(playThisTrackBtn);

    useStemsToggle.setButtonText("Usar Stems IA (A/B)");
    useStemsToggle.setToggleState(false, juce::dontSendNotification);
    useStemsToggle.onClick = [this] { setUseStemsPlayback(useStemsToggle.getToggleState()); };
    addAndMakeVisible(useStemsToggle);

    stemNoGuitarBtn.setButtonText("Quitar Guit.");
    stemNoGuitarBtn.setTooltip(juce::String::fromUTF8("Silencia el stem de guitarra estimado por IA para tocar encima con AmpliTube"));
    stemNoGuitarBtn.onClick = [this]
    {
        if (audioEngine.getStemPlayer().muteGuitar())
            updateStatus(juce::String::fromUTF8("Stems IA: guitarra silenciada (acompañamiento activo; tu guitarra sigue por AmpliTube)."));
    };
    addAndMakeVisible(stemNoGuitarBtn);

    stemSoloGuitarBtn.setButtonText("Solo Guit.");
    stemSoloGuitarBtn.onClick = [this]
    {
        if (audioEngine.getStemPlayer().soloGuitar())
            updateStatus(juce::String::fromUTF8("Stems IA: solo pista de guitarra estimada."));
    };
    addAndMakeVisible(stemSoloGuitarBtn);

    stemNoVocalsBtn.setButtonText("Quitar Voz");
    stemNoVocalsBtn.onClick = [this]
    {
        if (audioEngine.getStemPlayer().muteVocals())
            updateStatus(juce::String::fromUTF8("Stems IA: voz silenciada."));
    };
    addAndMakeVisible(stemNoVocalsBtn);

    stemSoloDrumsBtn.setButtonText(juce::String::fromUTF8("Solo Bat."));
    stemSoloDrumsBtn.onClick = [this]
    {
        if (audioEngine.getStemPlayer().soloDrums())
            updateStatus(juce::String::fromUTF8("Stems IA: solo batería estimada."));
    };
    addAndMakeVisible(stemSoloDrumsBtn);

    stemRestoreBtn.setButtonText("Restaurar IA");
    stemRestoreBtn.onClick = [this]
    {
        audioEngine.getStemPlayer().restoreAllStems();
        updateStatus(juce::String::fromUTF8("Stems IA: mezcla completa restaurada."));
    };
    addAndMakeVisible(stemRestoreBtn);

    stemNoticeLabel.setFont(ds::uiFont(10.0f));
    stemNoticeLabel.setColour(juce::Label::textColourId, ds::color::kTextMuted);
    stemNoticeLabel.setText(juce::String::fromUTF8("Stems IA: sin separar aún (separa un audio local en pestaña Sync)."), juce::dontSendNotification);
    addAndMakeVisible(stemNoticeLabel);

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

    separateStemsButton.setButtonText("Separar Stems (IA)");
    separateStemsButton.setTooltip(juce::String::fromUTF8("Separa el audio local autorizado en 6 pistas (voz, batería, bajo, guitarra, piano, otros) con IA 100 % local."));
    separateStemsButton.onClick = [this]
    {
        if (stemRunning.load(std::memory_order_acquire))
            cancelStemSeparationIfRunning();
        else
            runLocalStemSeparation();
    };
    addAndMakeVisible(separateStemsButton);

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

    // Right Tab 4: Scene Automation per Song & Bar Occurrence
    autoHeaderLabel.setText(juce::String::fromUTF8("AUTOMATIZACIÓN DE ESCENAS (OPT-IN)"), juce::dontSendNotification);
    autoHeaderLabel.setFont(ds::monoFont(11.0f, true));
    autoHeaderLabel.setColour(juce::Label::textColourId, ds::color::kAccentCopper);
    addAndMakeVisible(autoHeaderLabel);

    autoEnableToggle.setButtonText("Activar");
    autoEnableToggle.setToggleState(false, juce::dontSendNotification);
    autoEnableToggle.onClick = [this]
    {
        sceneAutomationDoc.setAutomationEnabled(autoEnableToggle.getToggleState());
        rearmSceneAutomation();
        refreshAutomationUi();
    };
    addAndMakeVisible(autoEnableToggle);

    autoPanicOffButton.setButtonText("Desactivar");
    autoPanicOffButton.setTooltip(juce::String::fromUTF8("Desactiva la automatización al instante y devuelve control manual"));
    autoPanicOffButton.onClick = [this]
    {
        sceneAutomationDoc.setAutomationEnabled(false);
        autoEnableToggle.setToggleState(false, juce::dontSendNotification);
        sceneAutomationEngine.disarm();
        refreshAutomationUi();
        updateStatus(juce::String::fromUTF8("Automatización desactivada: control manual restaurado."));
    };
    addAndMakeVisible(autoPanicOffButton);

    autoOverrideBox.addItem("Auto normal", 1);
    autoOverrideBox.addItem("Manual hasta sig. cue", 2);
    autoOverrideBox.addItem("Bloquear escena", 3);
    autoOverrideBox.setSelectedId(1, juce::dontSendNotification);
    autoOverrideBox.onChange = [this]
    {
        const int id = autoOverrideBox.getSelectedId();
        if (id == 2) sceneAutomationEngine.setOverrideMode(omnitabs::SceneOverrideMode::untilNextCue);
        else if (id == 3) sceneAutomationEngine.setOverrideMode(omnitabs::SceneOverrideMode::lockedUntilReenabled);
        else sceneAutomationEngine.setOverrideMode(omnitabs::SceneOverrideMode::none);
        refreshAutomationUi();
    };
    addAndMakeVisible(autoOverrideBox);

    autoSeekPolicyBox.addItem("Seek: última escena previa", 1);
    autoSeekPolicyBox.addItem("Seek: mantener manual", 2);
    autoSeekPolicyBox.setSelectedId(1, juce::dontSendNotification);
    autoSeekPolicyBox.onChange = [this]
    {
        sceneAutomationDoc.setSeekPolicy(autoSeekPolicyBox.getSelectedId() == 2
            ? omnitabs::SceneSeekPolicy::keepManual
            : omnitabs::SceneSeekPolicy::restoreLastPriorCue);
        rearmSceneAutomation();
        refreshAutomationUi();
    };
    addAndMakeVisible(autoSeekPolicyBox);

    autoStatusBanner.setFont(ds::uiFont(10.5f));
    autoStatusBanner.setColour(juce::Label::textColourId, ds::color::kTextSecondary);
    autoStatusBanner.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(autoStatusBanner);

    autoCueSceneBox.setTextWhenNothingSelected("Elegir escena...");
    addAndMakeVisible(autoCueSceneBox);

    autoCueActionBox.addItem("Snapshot VST3", 1);
    autoCueActionBox.addItem("MIDI PC/CC (lock-free)", 2);
    autoCueActionBox.addItem("Aviso manual", 3);
    autoCueActionBox.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(autoCueActionBox);

    autoPreRollLabel.setText("Pre-roll ms:", juce::dontSendNotification);
    autoPreRollLabel.setFont(ds::monoFont(10.5f));
    addAndMakeVisible(autoPreRollLabel);

    autoPreRollSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    autoPreRollSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 42, 20);
    autoPreRollSlider.setRange(0.0, 300.0, 5.0);
    autoPreRollSlider.setValue(30.0, juce::dontSendNotification);
    addAndMakeVisible(autoPreRollSlider);

    autoAddCueButton.setButtonText("+ En compás");
    autoAddCueButton.onClick = [this]
    {
        if (!currentSong.has_value())
        {
            updateStatus("Carga primero una canción para programar cues.");
            return;
        }
        const int sIdx = autoCueSceneBox.getSelectedItemIndex();
        const bool hasScene = (sIdx >= 0 && sIdx < static_cast<int>(cachedScenes.size()));
        const auto actId = autoCueActionBox.getSelectedId();
        const auto actType = (actId == 2) ? omnitabs::SceneCueActionType::midiProgramOrCc
                           : (actId == 3) ? omnitabs::SceneCueActionType::manualReminder
                                          : omnitabs::SceneCueActionType::snapshot;
        if (actType == omnitabs::SceneCueActionType::snapshot && !hasScene)
        {
            updateStatus("Guarda o selecciona una escena de AmpliTube para añadir un cue Snapshot.");
            return;
        }

        const auto snap = transport.getSnapshot();
        omnitabs::SceneCue cue;
        cue.songId = currentSong->id;
        cue.scoreRevisionHash = currentSong->scoreSha256Hex;
        cue.syncMapKey = activeSyncMap.mediaSourceKey;
        cue.barIndex = std::max(0, snap.state == omnitabs::TransportState::playing ? snap.currentBarIndex : lastClickedBarIndex);
        cue.barPosition = (snap.state == omnitabs::TransportState::playing) ? 0.0 : lastClickedBarPosition;
        cue.barOccurrence = 0;
        cue.actionType = actType;
        cue.preRollMs = autoPreRollSlider.getValue();
        if (hasScene)
        {
            cue.sceneId = cachedScenes[static_cast<size_t>(sIdx)].sceneId;
            cue.sceneNameHint = cachedScenes[static_cast<size_t>(sIdx)].name;
            cue.label = cue.sceneNameHint;
        }
        else
        {
            cue.label = (actType == omnitabs::SceneCueActionType::midiProgramOrCc) ? "MIDI PC 0" : "Aviso manual";
        }
        if (actType == omnitabs::SceneCueActionType::midiProgramOrCc)
        {
            cue.midiChannel = 1;
            cue.midiProgram = std::max(0, sIdx);
        }

        (void) sceneAutomationDoc.upsertCue(std::move(cue));
        sceneAutomationDoc.recomputeDerivedTimes(activeSyncMap);
        rearmSceneAutomation();
        refreshAutomationUi();
        updateStatus("Cue de escena añadido en compás " + juce::String(cue.barIndex + 1) + ".");
    };
    addAndMakeVisible(autoAddCueButton);

    autoTestCueButton.setButtonText("Probar");
    autoTestCueButton.onClick = [this]
    {
        const auto& cues = sceneAutomationDoc.getConfig().cues;
        const int idx = autoCueSelectBox.getSelectedItemIndex();
        if (idx >= 0 && idx < static_cast<int>(cues.size()))
            executeSceneCue(cues[static_cast<size_t>(idx)], nullptr);
    };
    addAndMakeVisible(autoTestCueButton);

    autoDupCueButton.setButtonText("Duplicar");
    autoDupCueButton.onClick = [this]
    {
        const auto& cues = sceneAutomationDoc.getConfig().cues;
        const int idx = autoCueSelectBox.getSelectedItemIndex();
        if (idx >= 0 && idx < static_cast<int>(cues.size()))
        {
            (void) sceneAutomationDoc.duplicateCueById(cues[static_cast<size_t>(idx)].id, 1);
            sceneAutomationDoc.recomputeDerivedTimes(activeSyncMap);
            rearmSceneAutomation();
            refreshAutomationUi();
        }
    };
    addAndMakeVisible(autoDupCueButton);

    autoDelCueButton.setButtonText("Borrar");
    autoDelCueButton.onClick = [this]
    {
        const auto& cues = sceneAutomationDoc.getConfig().cues;
        const int idx = autoCueSelectBox.getSelectedItemIndex();
        if (idx >= 0 && idx < static_cast<int>(cues.size()))
        {
            (void) sceneAutomationDoc.removeCueById(cues[static_cast<size_t>(idx)].id);
            rearmSceneAutomation();
            refreshAutomationUi();
        }
    };
    addAndMakeVisible(autoDelCueButton);

    autoUndoButton.setButtonText("Undo");
    autoUndoButton.onClick = [this]
    {
        if (sceneAutomationDoc.undo())
        {
            rearmSceneAutomation();
            refreshAutomationUi();
        }
    };
    addAndMakeVisible(autoUndoButton);

    autoRedoButton.setButtonText("Redo");
    autoRedoButton.onClick = [this]
    {
        if (sceneAutomationDoc.redo())
        {
            rearmSceneAutomation();
            refreshAutomationUi();
        }
    };
    addAndMakeVisible(autoRedoButton);

    autoSaveButton.setButtonText("Guardar");
    autoSaveButton.onClick = [this]
    {
        if (currentSong.has_value() && omnitabs::SceneAutomationDocument::saveForSong(appPaths, sceneAutomationDoc))
            updateStatus("Automatización de escenas guardada.");
        else
            updateStatus("No se pudo guardar la automatización (carga una canción primero).");
    };
    addAndMakeVisible(autoSaveButton);

    autoCueSelectBox.setTextWhenNothingSelected("Sin cues programados");
    addAndMakeVisible(autoCueSelectBox);

    autoCueListPreview.setMultiLine(true);
    autoCueListPreview.setReadOnly(true);
    autoCueListPreview.setFont(ds::monoFont(10.5f));
    autoCueListPreview.setColour(juce::TextEditor::backgroundColourId, ds::color::kBgPanel);
    addAndMakeVisible(autoCueListPreview);

    // Bottom transport bar
    playPauseButton.setButtonText("Play");
    playPauseButton.onClick = [this] { togglePlayPause(); };
    addAndMakeVisible(playPauseButton);

    stopButton.setButtonText("Stop");
    stopButton.onClick = [this] { stopPlayback(); };
    addAndMakeVisible(stopButton);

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

    statusLabel.setText(juce::String::fromUTF8("OmniTabs listo. Banco activo: ") + soundFontManager.getActiveSoundFont().displayName,
                        juce::dontSendNotification);
    statusLabel.setFont(ds::uiFont(11.5f));
    statusLabel.setColour(juce::Label::textColourId, ds::color::kTextMuted);
    addAndMakeVisible(statusLabel);

    refreshSoundFontSelector();
    refreshSoundFontDiagnostics();
    refreshLibraryView();
    refreshSceneAssociations();
    refreshSyncPointsLabel();
    setRightPanelTab(RightPanelTab::mixer);
}

OmniTabsComponent::~OmniTabsComponent()
{
    stopTimer();
    songsterrWindow.reset();
    cancelSongsterrIfRunning();
    cancelAlignmentIfRunning();
    cancelBulkImportIfRunning();
    cancelStemSeparationIfRunning();
    if (transport.getSnapshot().mode == omnitabs::SyncClockMode::localAudioNative)
    {
        audioEngine.getBackingTrackPlayer().setPlaying(false);
        audioEngine.getStemPlayer().setPlaying(false);
    }
    webView.reset();
}

void OmniTabsComponent::onModuleActivated(bool headlessCaptureMode)
{
    moduleActive = true;
    soundFontManager.setBundledAssetsDir(locateOmniTabsAssetsDir());
    refreshSoundFontSelector();
    refreshSoundFontDiagnostics();
    refreshSceneAssociations();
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
        playThisTrackBtn.setButtonText("Tocar esta pista");
        if (currentSong.has_value())
        {
            mixerModel.setScoreRevisionHash(currentSong->scoreSha256Hex);
            omnitabs::TrackMixerModel::loadAndApplyForSong(appPaths, currentSong->id, mixerModel, currentSong->scoreSha256Hex);
            if (mixerModel.hadRevisionMismatchOnLastLoad())
            {
                updateStatus(juce::String::fromUTF8("Aviso: la revisión de la partitura cambió; mezcla remapeada por ID estable de pista."));
            }
        }

        masterSynthVolSlider.setValue(std::round(mixerModel.getMasterSynthVolume() * 100.0), juce::dontSendNotification);
        rebuildMixerRows();
        evalJs("window.OmniTabsBridge && window.OmniTabsBridge.applyFullMixState("
               + jsQuoted(mixerModel.toAlphaTabBridgeJson()) + ");");

        if (trackBox.getNumItems() > 0)
        {
            const int pref = currentSong.has_value()
                ? std::clamp(currentSong->preferredTrackIndex, 0, trackBox.getNumItems() - 1) : 0;
            trackBox.setSelectedItemIndex(pref, juce::dontSendNotification);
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
        evaluateSceneAutomation(snap.sessionGeneration, snap.mediaTimeMs,
                                snap.state == omnitabs::TransportState::playing, snap.playbackSpeed);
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
            audioEngine.getStemPlayer().seekSeconds(targetMs / 1000.0);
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
            evaluateSceneAutomation(snap.sessionGeneration, snap.mediaTimeMs,
                                    snap.state == omnitabs::TransportState::playing, snap.playbackSpeed);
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
        const bool usingStems = useStemsPlayback && audioEngine.getStemPlayer().isLoaded();
        const auto bt = audioEngine.getBackingTrackPlayer().getTelemetry();
        const auto st = audioEngine.getStemPlayerTelemetry();
        const bool activeLoaded = usingStems ? st.loaded : bt.loaded;
        const bool activePlaying = usingStems ? st.playing : bt.playing;
        const double posMs = (usingStems ? st.positionSeconds : bt.positionSeconds) * 1000.0;

        if (activeLoaded)
        {
            lastWebMediaTimeMs = posMs;
            double seekBack = -1.0;
            if (transport.onClockTimeUpdate(snap.sessionGeneration, posMs, activeSyncMap, seekBack))
            {
                if (seekBack >= 0.0)
                {
                    if (usingStems)
                    {
                        audioEngine.getStemPlayer().seekSeconds(seekBack / 1000.0);
                        const double newSpd = transport.getSnapshot().playbackSpeed;
                        audioEngine.getStemPlayer().setPlaybackSpeed(newSpd);
                        speedSlider.setValue(newSpd, juce::dontSendNotification);
                    }
                    else
                    {
                        audioEngine.getBackingTrackPlayer().seekSeconds(seekBack / 1000.0);
                        const double newSpd = transport.getSnapshot().playbackSpeed;
                        audioEngine.getBackingTrackPlayer().setPlaybackSpeed(newSpd);
                        speedSlider.setValue(newSpd, juce::dontSendNotification);
                    }
                }
                evalJs("window.OmniTabsBridge && window.OmniTabsBridge.updateExternalPositionMs(" + juce::String(posMs, 1) + ");");
                const auto updated = transport.getSnapshot();
                timeReadoutLabel.setText(formatTimeMs(updated.mediaTimeMs) + " | Compas " + juce::String(updated.currentBarIndex + 1),
                                         juce::dontSendNotification);
                evaluateSceneAutomation(updated.sessionGeneration, updated.mediaTimeMs, activePlaying, updated.playbackSpeed);
            }
            playPauseButton.setButtonText(activePlaying ? "Pausa" : "Play");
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
    rightTabAutoBtn.setColour(juce::TextButton::buttonColourId,
        tab == RightPanelTab::automation ? ds::color::kSelection : ds::color::kBgElevated);
    if (tab == RightPanelTab::automation)
        refreshAutomationUi();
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

    autoCueSceneBox.clear(juce::dontSendNotification);
    for (size_t i = 0; i < cachedScenes.size(); ++i)
        autoCueSceneBox.addItem(cachedScenes[i].name, static_cast<int>(i) + 1);
    if (!cachedScenes.empty() && autoCueSceneBox.getSelectedId() == 0)
        autoCueSceneBox.setSelectedId(1, juce::dontSendNotification);
}

void OmniTabsComponent::notifyManualSceneOverride(const juce::String& sceneId)
{
    if (sceneAutomationEngine.isAutomationActive())
    {
        sceneAutomationEngine.notifyManualSceneChange(sceneId);
        autoOverrideBox.setSelectedId(2, juce::dontSendNotification);
        refreshAutomationUi();
    }
}

void OmniTabsComponent::rearmSceneAutomation()
{
    const auto snap = transport.getSnapshot();
    sceneAutomationDoc.recomputeDerivedTimes(activeSyncMap);
    sceneAutomationEngine.armSession(snap.sessionGeneration, snap.mode, sceneAutomationDoc, activeSyncMap, &sceneManager);
}

void OmniTabsComponent::executeSceneCue(const omnitabs::SceneCue& cue, const omnitabs::PreloadedScenePayload* preloaded)
{
    if (cue.actionType == omnitabs::SceneCueActionType::manualReminder)
    {
        updateStatus(juce::String::fromUTF8("Recordatorio de escena -> «")
                     + (cue.label.isNotEmpty() ? cue.label : cue.sceneNameHint) + "»");
        return;
    }

    if (cue.actionType == omnitabs::SceneCueActionType::midiProgramOrCc)
    {
        bool ok = false;
        if (cue.midiProgram >= 0)
            ok = audioEngine.enqueueAutomationMidiMessage(juce::MidiMessage::programChange(cue.midiChannel, cue.midiProgram));
        if (cue.midiCcNumber >= 0)
            ok = audioEngine.enqueueAutomationMidiMessage(juce::MidiMessage::controllerEvent(cue.midiChannel, cue.midiCcNumber, cue.midiCcValue)) || ok;

        const bool tripped = sceneAutomationEngine.recordExecutionOutcome(ok, ok ? juce::String() : "Cola MIDI llena");
        if (tripped)
            autoEnableToggle.setToggleState(false, juce::dontSendNotification);
        updateStatus(ok ? ("Cue MIDI enviado -> " + cue.label) : "Cue MIDI omitido (cola llena).");
        return;
    }

    // Snapshot VST3 off-RT via single MainComponent host + RecoveryJournal
    juce::String err;
    const bool ok = (onAutomatedSceneLoadRequested != nullptr)
                        ? onAutomatedSceneLoadRequested(cue.sceneId, preloaded, err)
                        : false;
    const bool tripped = sceneAutomationEngine.recordExecutionOutcome(ok, err);
    if (tripped)
    {
        autoEnableToggle.setToggleState(false, juce::dontSendNotification);
        updateStatus(juce::String::fromUTF8("Automatización desactivada tras fallos repetidos: ") + err);
    }
    else if (!ok)
    {
        updateStatus(juce::String::fromUTF8("Cue omitido (sin bloquear transporte): ") + err);
    }
    else
    {
        updateStatus(juce::String::fromUTF8("Escena automatizada -> «")
                     + (cue.label.isNotEmpty() ? cue.label : cue.sceneNameHint) + "»");
    }
}

void OmniTabsComponent::evaluateSceneAutomation(uint64_t generation,
                                                double mediaTimeMs,
                                                bool isPlaying,
                                                double playbackSpeed)
{
    if (!sceneAutomationEngine.isAutomationActive())
        return;

    const auto eval = sceneAutomationEngine.evaluateAtTime(generation, mediaTimeMs, isPlaying, playbackSpeed);
    if (eval.triggered)
    {
        executeSceneCue(eval.cue, eval.hasPreloadedScene ? &eval.preloadedScene : nullptr);
        if (activeRightTab == RightPanelTab::automation)
            refreshAutomationUi();
    }
    else if (eval.statusNotice.isNotEmpty() && activeRightTab == RightPanelTab::automation)
    {
        refreshAutomationUi();
    }
}

void OmniTabsComponent::refreshAutomationUi()
{
    const auto& cfg = sceneAutomationDoc.getConfig();
    const auto snap = transport.getSnapshot();

    autoEnableToggle.setToggleState(cfg.automationEnabled && !sceneAutomationEngine.isCircuitBreakerTripped(), juce::dontSendNotification);
    autoSeekPolicyBox.setSelectedId(cfg.seekPolicy == omnitabs::SceneSeekPolicy::keepManual ? 2 : 1, juce::dontSendNotification);

    juce::String banner = omnitabs::SceneAutomationEngine::getBackendPrecisionSummary(snap.mode);
    if (const auto next = sceneAutomationEngine.getNextUpcomingCue(snap.mediaTimeMs))
    {
        banner += "\nSiguiente: " + (next->label.isNotEmpty() ? next->label : next->sceneNameHint)
                + " (Compás " + juce::String(next->barIndex + 1) + ", oc." + juce::String(next->barOccurrence + 1) + ")";
    }
    if (currentSong.has_value() && sceneAutomationDoc.hasRevisionMismatch(currentSong->scoreSha256Hex))
        banner += "\nAVISO: revisión de partitura distinta a la guardada.";
    if (sceneAutomationDoc.hasSyncMapMismatch(activeSyncMap.mediaSourceKey))
        banner += "\nAVISO: SyncMap distinto al guardado.";
    if (sceneAutomationEngine.getMissingPreloadedSceneCount() > 0)
        banner += "\nAVISO: " + juce::String(sceneAutomationEngine.getMissingPreloadedSceneCount()) + " escena(s) faltante(s).";
    if (sceneAutomationEngine.isCircuitBreakerTripped())
        banner += "\nPROTECCIÓN: desactivada tras fallos consecutivos.";
    autoStatusBanner.setText(banner, juce::dontSendNotification);

    const int prevSel = autoCueSelectBox.getSelectedItemIndex();
    autoCueSelectBox.clear(juce::dontSendNotification);
    juce::String preview;
    for (size_t i = 0; i < cfg.cues.size(); ++i)
    {
        const auto& c = cfg.cues[i];
        const auto title = "C" + juce::String(c.barIndex + 1) + "." + juce::String(static_cast<int>(std::round(c.barPosition * 4.0)) + 1)
                         + " (oc" + juce::String(c.barOccurrence + 1) + ") -> "
                         + (c.label.isNotEmpty() ? c.label : c.sceneNameHint);
        autoCueSelectBox.addItem(title, static_cast<int>(i) + 1);
        preview += title + " [" + omnitabs::SceneAutomationDocument::actionTypeToString(c.actionType)
                + ", " + formatTimeMs(c.derivedTimeMs) + "]\n";
    }
    if (!cfg.cues.empty())
        autoCueSelectBox.setSelectedItemIndex(std::clamp(prevSel, 0, static_cast<int>(cfg.cues.size()) - 1), juce::dontSendNotification);
    if (preview.isEmpty())
        preview = juce::String::fromUTF8("Sin cues programados.\nElige escena y pulsa '+ En compás'.\nLa automatización es opt-in y nunca altera la partitura original.");
    autoCueListPreview.setText(preview, juce::dontSendNotification);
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

    // Load per-song Scene Automation (opt-in; never auto-loads scene on open unless explicitly preferred)
    omnitabs::SceneAutomationDocument loadedAuto;
    if (omnitabs::SceneAutomationDocument::loadForSong(appPaths, entry.id, loadedAuto))
        sceneAutomationDoc = std::move(loadedAuto);
    else
        sceneAutomationDoc.resetForSong(entry.id, entry.scoreSha256Hex, activeSyncMap.mediaSourceKey);
    rearmSceneAutomation();
    refreshAutomationUi();
    if (sceneAutomationDoc.getConfig().autoLoadInitialSceneOnOpen
        && entry.linkedSceneId.isNotEmpty() && onLoadSceneRequested)
    {
        onLoadSceneRequested(entry.linkedSceneId);
    }

    // Load cached StemSet for this song if present (read-only validation)
    activeStemSet.reset();
    useStemsPlayback = false;
    audioEngine.unloadStemSet();
    ai::StemSetRecord loadedStems;
    if (stemSetManager.loadForSong(entry.id, loadedStems))
    {
        juce::String stemErr;
        if (ai::StemSetManager::validateStemSetFiles(loadedStems, stemErr) && audioEngine.loadStemSet(loadedStems, stemErr))
            activeStemSet = std::move(loadedStems);
    }
    refreshStemUi();

    if (entry.linkedYouTubeVideoId.isNotEmpty())
        youtubeUrlBox.setText(entry.linkedYouTubeVideoId, juce::dontSendNotification);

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
                juce::String::fromUTF8("Importar lista de canciones / playlist (TXT, CSV, JSON, M3U)"),
                juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                "*.txt;*.csv;*.json;*.m3u;*.m3u8");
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
    rearmSceneAutomation();
    refreshAutomationUi();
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
        const bool usingStems = useStemsPlayback && audioEngine.getStemPlayer().isLoaded();
        if (usingStems)
        {
            audioEngine.getBackingTrackPlayer().setPlaying(false);
            const bool nextPlay = !audioEngine.getStemPlayerTelemetry().playing;
            audioEngine.getStemPlayer().setPlaying(nextPlay);
            transport.setState(nextPlay ? omnitabs::TransportState::playing : omnitabs::TransportState::paused);
            playPauseButton.setButtonText(nextPlay ? "Pausa" : "Play");
            if (nextPlay) startTimerHz(20);
            else stopTimer();
        }
        else
        {
            audioEngine.getStemPlayer().setPlaying(false);
            const bool nextPlay = !audioEngine.getBackingTrackPlayer().getTelemetry().playing;
            audioEngine.getBackingTrackPlayer().setPlaying(nextPlay);
            transport.setState(nextPlay ? omnitabs::TransportState::playing : omnitabs::TransportState::paused);
            playPauseButton.setButtonText(nextPlay ? "Pausa" : "Play");
            if (nextPlay) startTimerHz(20);
            else stopTimer();
        }
    }
}

void OmniTabsComponent::stopPlayback()
{
    stopTimer();
    audioEngine.getBackingTrackPlayer().setPlaying(false);
    audioEngine.getBackingTrackPlayer().seekSeconds(0.0);
    audioEngine.getStemPlayer().setPlaying(false);
    audioEngine.getStemPlayer().seekSeconds(0.0);
    evalJs("window.OmniTabsBridge && window.OmniTabsBridge.stop();");
    transport.setState(omnitabs::TransportState::stopped);
    playPauseButton.setButtonText("Play");
    rearmSceneAutomation();
}

void OmniTabsComponent::cancelStemSeparationIfRunning()
{
    stemCancelFlag.store(true, std::memory_order_release);
    if (stemThread != nullptr && stemThread->joinable())
        stemThread->join();
    stemThread.reset();
    stemRunning.store(false, std::memory_order_release);
    separateStemsButton.setButtonText("Separar Stems (IA)");
}

void OmniTabsComponent::setUseStemsPlayback(bool useStems)
{
    if (useStems && !audioEngine.getStemPlayer().isLoaded())
    {
        useStemsToggle.setToggleState(false, juce::dontSendNotification);
        updateStatus(juce::String::fromUTF8("No hay stems IA cargados para esta canción."));
        return;
    }

    const bool wasPlaying = useStemsPlayback
                                ? audioEngine.getStemPlayerTelemetry().playing
                                : audioEngine.getBackingTrackPlayer().getTelemetry().playing;
    const double curSec = useStemsPlayback
                              ? audioEngine.getStemPlayerTelemetry().positionSeconds
                              : audioEngine.getBackingTrackPlayer().getTelemetry().positionSeconds;

    audioEngine.getBackingTrackPlayer().setPlaying(false);
    audioEngine.getStemPlayer().setPlaying(false);
    useStemsPlayback = useStems;
    useStemsToggle.setToggleState(useStems, juce::dontSendNotification);

    const double spd = transport.getSnapshot().playbackSpeed;
    if (useStems)
    {
        audioEngine.getStemPlayer().setPlaybackSpeed(spd);
        audioEngine.getStemPlayer().seekSeconds(curSec);
        audioEngine.getStemPlayer().setPlaying(wasPlaying);
        updateStatus(juce::String::fromUTF8("Modo A/B: Stems IA activos (estimados por IA; tu guitarra sigue por AmpliTube)."));
    }
    else
    {
        audioEngine.getBackingTrackPlayer().setPlaybackSpeed(spd);
        audioEngine.getBackingTrackPlayer().seekSeconds(curSec);
        audioEngine.getBackingTrackPlayer().setPlaying(wasPlaying);
        updateStatus(juce::String::fromUTF8("Modo A/B: Audio Local original activo."));
    }
}

void OmniTabsComponent::refreshStemUi()
{
    const bool hasStems = activeStemSet.has_value() && audioEngine.getStemPlayer().isLoaded();
    useStemsToggle.setEnabled(hasStems);
    useStemsToggle.setToggleState(hasStems && useStemsPlayback, juce::dontSendNotification);
    stemNoGuitarBtn.setEnabled(hasStems);
    stemSoloGuitarBtn.setEnabled(hasStems);
    stemNoVocalsBtn.setEnabled(hasStems);
    stemSoloDrumsBtn.setEnabled(hasStems);
    stemRestoreBtn.setEnabled(hasStems);

    if (hasStems)
    {
        stemNoticeLabel.setText(
            juce::String::fromUTF8("Stems IA (") + activeStemSet->modelId + ", "
            + juce::String(activeStemSet->stems.size()) + juce::String::fromUTF8(" pistas, estimado por IA — puede presentar sangrado; no separa lead/rítmica)."),
            juce::dontSendNotification);
    }
    else
    {
        stemNoticeLabel.setText(
            juce::String::fromUTF8("Stems IA: sin separar aún (carga un audio local y pulsa 'Separar Stems (IA)' en pestaña Sync)."),
            juce::dontSendNotification);
    }
}

void OmniTabsComponent::runLocalStemSeparation()
{
    if (transport.getSnapshot().mode == omnitabs::SyncClockMode::youtubeIframe)
    {
        updateStatus(juce::String::fromUTF8("YouTube no permite separar audio: carga un archivo de audio local autorizado en modo Audio Local."));
        return;
    }

    const auto localAudio = audioEngine.getBackingTrackPlayer().getLoadedFile();
    if (!localAudio.existsAsFile())
    {
        updateStatus(juce::String::fromUTF8("Carga primero un archivo de audio local autorizado (WAV/FLAC/MP3/OGG) para separar stems."));
        return;
    }

    AppSettings appSettings(appPaths);
    const auto sd = appSettings.load();
    const juce::File aiRoot = sd.customAiStorageDir.isNotEmpty()
                                  ? juce::File(sd.customAiStorageDir)
                                  : appPaths.getDefaultAiRootDir();
    stemSetManager.setCustomAiRootDir(aiRoot);

    const auto pyExe = aiRoot.getChildFile("venv").getChildFile("Scripts").getChildFile("python.exe");
    const auto workerPy = juce::File::getSpecialLocation(juce::File::currentExecutableFile)
                              .getParentDirectory().getChildFile("ai_worker").getChildFile("ai_worker.py");
    if (!pyExe.existsAsFile() || !workerPy.existsAsFile())
    {
        updateStatus(juce::String::fromUTF8("Entorno IA local no instalado en ") + aiRoot.getFullPathName()
                     + juce::String::fromUTF8(". Configura la ruta en Ajustes -> IA Local o ejecuta scripts/setup-local-ai.ps1 -AcceptDownload."));
        return;
    }

    cancelStemSeparationIfRunning();
    stemCancelFlag.store(false, std::memory_order_release);
    stemRunning.store(true, std::memory_order_release);
    separateStemsButton.setButtonText("Cancelar IA");
    updateStatus(juce::String::fromUTF8("Iniciando separación local de stems (htdemucs_6s, 100 % offline)..."));

    const juce::String songId = currentSong.has_value() ? currentSong->id : "ad_hoc_audio";
    const auto devPref = (sd.aiDevicePreference == 1) ? ai::ComputeDevicePreference::gpuOnly
                       : (sd.aiDevicePreference == 2) ? ai::ComputeDevicePreference::cpuOnly
                                                      : ai::ComputeDevicePreference::autoBest;
    const int maxThreads = sd.aiMaxCpuThreads;
    juce::Component::SafePointer<OmniTabsComponent> safeThis(this);

    stemThread = std::make_unique<std::thread>(
        [safeThis, this, localAudio, aiRoot, pyExe, workerPy, songId, devPref, maxThreads]()
    {
        juce::String shaErr;
        const auto mediaSha = ai::LocalModelManager::computeFileSha256Hex(localAudio, shaErr);
        const auto cacheKey = ai::LocalModelManager::computeCacheKey(mediaSha, "htdemucs_6s", "v4", "{}", "1");

        ai::StemSetRecord cachedRec;
        juce::String valErr;
        if (stemSetManager.loadFromCache(cacheKey, cachedRec)
            && ai::StemSetManager::validateStemSetFiles(cachedRec, valErr))
        {
            cachedRec.songId = songId;
            (void) stemSetManager.saveToCacheAndSong(cachedRec);
            juce::MessageManager::callAsync([safeThis, cachedRec]() mutable
            {
                if (safeThis == nullptr) return;
                safeThis->stemRunning.store(false, std::memory_order_release);
                safeThis->separateStemsButton.setButtonText("Separar Stems (IA)");
                juce::String loadErr;
                if (safeThis->audioEngine.loadStemSet(cachedRec, loadErr))
                {
                    safeThis->activeStemSet = std::move(cachedRec);
                    safeThis->refreshStemUi();
                    safeThis->updateStatus(juce::String::fromUTF8("Stems cargados desde caché local (0 s). Activa 'Usar Stems IA' en Mezclador."));
                }
            });
            return;
        }

        stemComputeService.setWorkerCommand(pyExe, { workerPy.getFullPathName() });
        stemComputeService.setAudioBusyCallback([this]() { return audioEngine.getRecorderTelemetry().recording; });

        ai::ComputeJobRequest req;
        req.jobId = "stems_" + cacheKey.substring(0, 12);
        req.type = ai::ComputeJobType::stemSeparation;
        req.inputFile = localAudio;
        req.outputDir = stemSetManager.getStemCacheDir(cacheKey);
        req.modelId = "htdemucs_6s";
        req.devicePreference = devPref;
        req.maxCpuThreads = maxThreads;
        req.timeoutMs = 600000;
        req.requiredFreeBytes = 256LL * 1024LL * 1024LL;
        auto opts = std::make_unique<juce::DynamicObject>();
        opts->setProperty("aiRootDir", aiRoot.getFullPathName());
        opts->setProperty("allowInitialModelDownload", false);
        req.options = juce::var(opts.release());

        const auto res = stemComputeService.runJob(req, &stemCancelFlag, [safeThis](const ai::ComputeJobEvent& ev)
        {
            if (ev.stageMessage.isNotEmpty())
            {
                const auto msg = ev.stageMessage;
                juce::MessageManager::callAsync([safeThis, msg]()
                {
                    if (safeThis != nullptr)
                        safeThis->updateStatus("IA Stems: " + msg);
                });
            }
        });

        ai::StemSetRecord newRec;
        juce::String finalErr = res.errorMessage;
        bool ok = res.ok;
        if (ok)
        {
            newRec.stemSetId = req.jobId;
            newRec.songId = songId;
            newRec.sourceAudioPath = localAudio.getFullPathName();
            newRec.sourceAudioSha256 = mediaSha;
            newRec.cacheKey = cacheKey;
            newRec.modelId = "htdemucs_6s";
            newRec.modelRevision = res.modelRevision;
            newRec.deviceUsed = res.deviceUsed;
            newRec.elapsedMs = res.elapsedMs;
            newRec.peakVramMb = res.peakVramMb;
            if (auto* mObj = res.metrics.getDynamicObject())
                newRec.rtf = static_cast<double>(mObj->getProperty("rtf"));

            for (const auto& artPath : res.artifacts)
            {
                const juce::File f(artPath);
                ai::StemTrackInfo st;
                st.name = f.getFileNameWithoutExtension().toLowerCase();
                st.displayName = ai::StemSetManager::stemDisplayLabel(st.name);
                st.filePath = f.getFullPathName();
                newRec.stems.push_back(std::move(st));
            }
            ok = ai::StemSetManager::validateStemSetFiles(newRec, finalErr);
            if (ok)
                (void) stemSetManager.saveToCacheAndSong(newRec);
        }

        juce::MessageManager::callAsync([safeThis, ok, newRec, finalErr]() mutable
        {
            if (safeThis == nullptr) return;
            safeThis->stemRunning.store(false, std::memory_order_release);
            safeThis->separateStemsButton.setButtonText("Separar Stems (IA)");
            if (!ok)
            {
                safeThis->updateStatus("IA Stems: " + finalErr);
                return;
            }
            juce::String loadErr;
            if (safeThis->audioEngine.loadStemSet(newRec, loadErr))
            {
                safeThis->activeStemSet = std::move(newRec);
                safeThis->refreshStemUi();
                safeThis->updateStatus(juce::String::fromUTF8("Stems separados en ")
                                       + safeThis->activeStemSet->deviceUsed + " ("
                                       + juce::String(safeThis->activeStemSet->elapsedMs / 1000.0, 1)
                                       + " s). Activa 'Usar Stems IA' en Mezclador.");
            }
            else
            {
                safeThis->updateStatus("Error cargando stems: " + loadErr);
            }
        });
    });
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
    playPauseButton.setBounds(botBar.removeFromLeft(64));
    botBar.removeFromLeft(6);
    stopButton.setBounds(botBar.removeFromLeft(54));
    botBar.removeFromLeft(10);
    speedLabel.setBounds(botBar.removeFromLeft(30));
    speedSlider.setBounds(botBar.removeFromLeft(134));
    botBar.removeFromLeft(10);
    loopToggle.setBounds(botBar.removeFromLeft(82));
    loopALabel.setBounds(botBar.removeFromLeft(18));
    loopAEditor.setBounds(botBar.removeFromLeft(36));
    botBar.removeFromLeft(4);
    loopBLabel.setBounds(botBar.removeFromLeft(18));
    loopBEditor.setBounds(botBar.removeFromLeft(36));
    botBar.removeFromLeft(8);
    speedTrainerToggle.setBounds(botBar.removeFromLeft(106));
    botBar.removeFromLeft(10);
    timeReadoutLabel.setBounds(botBar.removeFromLeft(136));
    botBar.removeFromLeft(8);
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
    const bool showAuto  = rightVisible && activeRightTab == RightPanelTab::automation;

    rightTabMixerBtn.setVisible(rightVisible);
    rightTabSoundBtn.setVisible(rightVisible);
    rightTabSyncBtn.setVisible(rightVisible);
    rightTabAutoBtn.setVisible(rightVisible);

    for (auto* c : std::initializer_list<juce::Component*>{
             &mixerModeBanner, &masterSynthVolLabel, &masterSynthVolSlider,
             &externalVolLabel, &externalVolSlider, &mixNoLeadBtn, &mixSoloAccompBtn,
             &mixMuteAllBtn, &mixRestoreBtn, &playThisTrackBtn,
             &useStemsToggle, &stemNoGuitarBtn, &stemSoloGuitarBtn, &stemNoVocalsBtn,
             &stemSoloDrumsBtn, &stemRestoreBtn, &stemNoticeLabel, &mixerViewport })
        c->setVisible(showMixer);

    for (auto* c : std::initializer_list<juce::Component*>{
             &sfHeaderLabel, &soundFontBox, &importSfButton, &fallbackSfButton, &sfDiagnosticsBox })
        c->setVisible(showSound);

    for (auto* c : std::initializer_list<juce::Component*>{
             &sourceHeaderLabel, &clockModeBox, &loadLocalAudioButton, &alignAudioButton,
             &separateStemsButton, &youtubeUrlBox, &loadYouTubeButton, &syncHeaderLabel, &addSyncPointButton,
             &undoSyncButton, &redoSyncButton, &saveSyncButton, &leadInLabel, &leadInSlider,
             &syncPointsPreview, &rigAssocHeaderLabel, &linkedSceneBox, &loadLinkedSceneButton })
        c->setVisible(showSync);

    for (auto* c : std::initializer_list<juce::Component*>{
             &autoHeaderLabel, &autoEnableToggle, &autoPanicOffButton, &autoOverrideBox,
             &autoSeekPolicyBox, &autoStatusBanner, &autoCueSceneBox, &autoCueActionBox,
             &autoPreRollLabel, &autoPreRollSlider, &autoAddCueButton, &autoTestCueButton,
             &autoDupCueButton, &autoDelCueButton, &autoUndoButton, &autoRedoButton,
             &autoSaveButton, &autoCueSelectBox, &autoCueListPreview })
        c->setVisible(showAuto);

    if (rightVisible)
    {
        auto rightBar = area.removeFromRight(302).reduced(8, 6);
        auto tabRow = rightBar.removeFromTop(26);
        const int tw = (tabRow.getWidth() - 9) / 4;
        rightTabMixerBtn.setBounds(tabRow.removeFromLeft(tw)); tabRow.removeFromLeft(3);
        rightTabSoundBtn.setBounds(tabRow.removeFromLeft(tw)); tabRow.removeFromLeft(3);
        rightTabSyncBtn.setBounds(tabRow.removeFromLeft(tw));  tabRow.removeFromLeft(3);
        rightTabAutoBtn.setBounds(tabRow);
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
            rightBar.removeFromTop(4);

            playThisTrackBtn.setBounds(rightBar.removeFromTop(24));
            rightBar.removeFromTop(6);

            useStemsToggle.setBounds(rightBar.removeFromTop(22));
            rightBar.removeFromTop(3);
            auto stRow1 = rightBar.removeFromTop(22);
            const int stW = (stRow1.getWidth() - 6) / 3;
            stemNoGuitarBtn.setBounds(stRow1.removeFromLeft(stW)); stRow1.removeFromLeft(3);
            stemSoloGuitarBtn.setBounds(stRow1.removeFromLeft(stW)); stRow1.removeFromLeft(3);
            stemNoVocalsBtn.setBounds(stRow1);
            rightBar.removeFromTop(3);
            auto stRow2 = rightBar.removeFromTop(22);
            stemSoloDrumsBtn.setBounds(stRow2.removeFromLeft(stRow2.getWidth() / 2 - 2));
            stRow2.removeFromLeft(4);
            stemRestoreBtn.setBounds(stRow2);
            rightBar.removeFromTop(3);
            stemNoticeLabel.setBounds(rightBar.removeFromTop(28));
            rightBar.removeFromTop(6);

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
            rightBar.removeFromTop(4);
            separateStemsButton.setBounds(rightBar.removeFromTop(24));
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
        else if (showAuto)
        {
            autoHeaderLabel.setBounds(rightBar.removeFromTop(18));
            rightBar.removeFromTop(4);
            auto topRow = rightBar.removeFromTop(24);
            autoEnableToggle.setBounds(topRow.removeFromLeft(110));
            topRow.removeFromLeft(6);
            autoPanicOffButton.setBounds(topRow);
            rightBar.removeFromTop(4);
            autoOverrideBox.setBounds(rightBar.removeFromTop(24));
            rightBar.removeFromTop(4);
            autoSeekPolicyBox.setBounds(rightBar.removeFromTop(24));
            rightBar.removeFromTop(4);
            autoStatusBanner.setBounds(rightBar.removeFromTop(52));
            rightBar.removeFromTop(6);
            autoCueSceneBox.setBounds(rightBar.removeFromTop(24));
            rightBar.removeFromTop(4);
            autoCueActionBox.setBounds(rightBar.removeFromTop(24));
            rightBar.removeFromTop(4);
            auto preRow = rightBar.removeFromTop(22);
            autoPreRollLabel.setBounds(preRow.removeFromLeft(74));
            autoPreRollSlider.setBounds(preRow);
            rightBar.removeFromTop(6);
            auto actRow1 = rightBar.removeFromTop(24);
            autoAddCueButton.setBounds(actRow1.removeFromLeft(96));
            actRow1.removeFromLeft(4);
            autoTestCueButton.setBounds(actRow1.removeFromLeft(64));
            actRow1.removeFromLeft(4);
            autoDupCueButton.setBounds(actRow1);
            rightBar.removeFromTop(4);
            auto actRow2 = rightBar.removeFromTop(24);
            autoDelCueButton.setBounds(actRow2.removeFromLeft(64));
            actRow2.removeFromLeft(4);
            autoUndoButton.setBounds(actRow2.removeFromLeft(58));
            actRow2.removeFromLeft(4);
            autoRedoButton.setBounds(actRow2.removeFromLeft(58));
            actRow2.removeFromLeft(4);
            autoSaveButton.setBounds(actRow2);
            rightBar.removeFromTop(6);
            autoCueSelectBox.setBounds(rightBar.removeFromTop(24));
            rightBar.removeFromTop(4);
            autoCueListPreview.setBounds(rightBar);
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
        content.onImportRequested = [this](int64_t songId, bool forceRefresh)
        {
            startSongsterrImport(songId, forceRefresh);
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

    cancelSongsterrIfRunning();
    songsterrCancelFlag.store(false, std::memory_order_relaxed);
    songsterrRunning.store(true, std::memory_order_relaxed);

    if (songsterrWindow != nullptr)
        songsterrWindow->getSearchContent().setBusy(true, juce::String::fromUTF8("Buscando en Songsterr..."));
    updateStatus(juce::String::fromUTF8("Buscando en Songsterr: ") + trimmed + "...");

    juce::Component::SafePointer<OmniTabsComponent> safeThis(this);
    songsterrThread = std::make_unique<std::thread>([safeThis, trimmed]()
    {
        omnitabs::WinHttpSongsterrClient http;
        omnitabs::SongsterrClient client(http);
        std::atomic<bool> fallbackCancel { true };
        const std::atomic<bool>& cancelRef = (safeThis != nullptr) ? safeThis->songsterrCancelFlag : fallbackCancel;

        juce::String err;
        auto results = client.searchSongs(trimmed, 25, &err, &cancelRef);

        juce::MessageManager::callAsync([safeThis, results = std::move(results), err]() mutable
        {
            if (safeThis == nullptr)
                return;

            safeThis->songsterrRunning.store(false, std::memory_order_relaxed);
            if (err == "CANCELLED")
                return;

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
                                               + juce::String::fromUTF8(" resultados encontrados. Doble clic o 'Importar y abrir'."));
                }
            }

            safeThis->updateStatus(err.isNotEmpty() && results.empty()
                                       ? (juce::String::fromUTF8("Songsterr: ") + err)
                                       : (juce::String::fromUTF8("Songsterr: ") + juce::String(static_cast<int>(results.size())) + " resultados."));
        });
    });
}

void OmniTabsComponent::startSongsterrImport(int64_t songId, bool forceRefresh)
{
    if (songId <= 0)
        return;

    // 0-HTTP local cache hit in SongLibrary v2 unless forceRefresh is explicitly requested
    if (!forceRefresh)
    {
        if (const auto cached = library.findBySongsterrId(songId))
        {
            loadSongEntry(*cached);
            if (songsterrWindow != nullptr)
                songsterrWindow->setVisible(false);
            updateStatus(juce::String::fromUTF8("Abierta desde tu biblioteca local (0 peticiones HTTP): ")
                         + cached->artist + " - " + cached->title);
            return;
        }
    }

    cancelSongsterrIfRunning();
    songsterrCancelFlag.store(false, std::memory_order_relaxed);
    songsterrRunning.store(true, std::memory_order_relaxed);

    if (songsterrWindow != nullptr)
        songsterrWindow->getSearchContent().setBusy(true, juce::String::fromUTF8("Descargando metadatos y pistas desde Songsterr..."));
    updateStatus(juce::String::fromUTF8("Descargando canción Songsterr #") + juce::String(songId) + "...");

    juce::Component::SafePointer<OmniTabsComponent> safeThis(this);
    songsterrThread = std::make_unique<std::thread>([safeThis, songId]()
    {
        omnitabs::WinHttpSongsterrClient http;
        omnitabs::SongsterrClient client(http);
        std::atomic<bool> fallbackCancel { true };
        const std::atomic<bool>& cancelRef = (safeThis != nullptr) ? safeThis->songsterrCancelFlag : fallbackCancel;

        auto res = client.fetchSongBundle(songId, &cancelRef);
        std::string payloadUtf8;
        if (res.ok)
            payloadUtf8 = omnitabs::SongsterrClient::buildWebConversionPayloadJson(res).toStdString();

        juce::MessageManager::callAsync([safeThis, res = std::move(res), payloadUtf8 = std::move(payloadUtf8)]() mutable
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
    {
        std::lock_guard<std::mutex> lock(pendingSongsterrMutex);
        if (reqId != pendingSongsterrRequestId || !pendingSongsterrResult.has_value())
            return;
        bundle = std::move(pendingSongsterrResult);
        pendingSongsterrResult.reset();
        pendingSongsterrPayloadJson.clear();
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
    entry.preferredTrackIndex = bundle->defaultTrack;
    entry.variantGroupKey = omnitabs::SongLibrary::computeVariantGroupKey(entry.artist, entry.title);
    entry.licenseInfo = "Songsterr (importacion personal local)";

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
