#include "omnitabs/SyncMap.h"

#include <algorithm>
#include <cmath>

namespace omnitube::omnitabs
{
namespace
{
juce::String sourceToString(SyncPointSource src)
{
    switch (src)
    {
        case SyncPointSource::manual: return "manual";
        case SyncPointSource::assistedAligner: return "assisted_aligner";
        case SyncPointSource::imported: return "imported";
    }
    return "manual";
}

SyncPointSource stringToSource(const juce::String& s)
{
    if (s == "assisted_aligner") return SyncPointSource::assistedAligner;
    if (s == "imported") return SyncPointSource::imported;
    return SyncPointSource::manual;
}

bool isFiniteNonNegative(double v) noexcept
{
    return std::isfinite(v) && v >= 0.0;
}

bool pointSortLess(const SyncPoint& a, const SyncPoint& b) noexcept
{
    if (a.barIndex != b.barIndex)
        return a.barIndex < b.barIndex;
    if (a.barOccurrence != b.barOccurrence)
        return a.barOccurrence < b.barOccurrence;
    return a.barPosition < b.barPosition;
}
} // namespace

void SyncMap::pushUndoSnapshot()
{
    if (undoStack.size() >= kMaxUndoDepth)
        undoStack.erase(undoStack.begin());
    undoStack.push_back({ points, leadInOffsetMs });
    redoStack.clear();
}

bool SyncMap::validatePointList(const std::vector<SyncPoint>& pts, juce::String& outError)
{
    outError.clear();
    for (size_t i = 0; i < pts.size(); ++i)
    {
        const auto& p = pts[i];
        if (p.barIndex < 0)
        {
            outError = juce::String::fromUTF8("barIndex no puede ser negativo.");
            return false;
        }
        if (!std::isfinite(p.barPosition) || p.barPosition < 0.0 || p.barPosition >= 1.0)
        {
            outError = juce::String::fromUTF8("barPosition debe estar en el rango [0.0, 1.0).");
            return false;
        }
        if (p.barOccurrence < 0)
        {
            outError = juce::String::fromUTF8("barOccurrence no puede ser negativo.");
            return false;
        }
        if (!isFiniteNonNegative(p.mediaTimeMs))
        {
            outError = juce::String::fromUTF8("mediaTimeMs debe ser finito y >= 0.");
            return false;
        }
        if (!std::isfinite(p.confidence) || p.confidence < 0.0 || p.confidence > 1.0)
        {
            outError = juce::String::fromUTF8("confidence debe estar en [0.0, 1.0].");
            return false;
        }

        if (i > 0)
        {
            const auto& prev = pts[i - 1];
            const bool sameCoord = (prev.barIndex == p.barIndex)
                                && (prev.barOccurrence == p.barOccurrence)
                                && (std::abs(prev.barPosition - p.barPosition) < 1e-6);
            if (sameCoord)
            {
                outError = juce::String::fromUTF8("Existen puntos de sincronización duplicados en el mismo compás/posición.");
                return false;
            }
            if (p.mediaTimeMs < prev.mediaTimeMs)
            {
                outError = juce::String::fromUTF8("Los tiempos mediaTimeMs deben ser monótonamente crecientes con el avance de compases.");
                return false;
            }
        }
    }
    return true;
}

void SyncMap::clear()
{
    if (points.empty() && std::abs(leadInOffsetMs) < 1e-9)
        return;
    pushUndoSnapshot();
    points.clear();
    leadInOffsetMs = 0.0;
}

bool SyncMap::upsertPoint(const SyncPoint& point, juce::String* outError)
{
    auto candidate = points;
    bool replaced = false;
    for (auto& existing : candidate)
    {
        if (existing.barIndex == point.barIndex
            && existing.barOccurrence == point.barOccurrence
            && std::abs(existing.barPosition - point.barPosition) < 1e-4)
        {
            existing = point;
            replaced = true;
            break;
        }
    }
    if (!replaced)
        candidate.push_back(point);

    std::sort(candidate.begin(), candidate.end(), pointSortLess);

    juce::String err;
    if (!validatePointList(candidate, err))
    {
        if (outError != nullptr)
            *outError = err;
        return false;
    }

    pushUndoSnapshot();
    points = std::move(candidate);
    return true;
}

bool SyncMap::removePointAt(size_t index)
{
    if (index >= points.size())
        return false;
    pushUndoSnapshot();
    points.erase(points.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

bool SyncMap::setPoints(const std::vector<SyncPoint>& newPoints, juce::String* outError)
{
    auto sorted = newPoints;
    std::sort(sorted.begin(), sorted.end(), pointSortLess);
    juce::String err;
    if (!validatePointList(sorted, err))
    {
        if (outError != nullptr)
            *outError = err;
        return false;
    }
    pushUndoSnapshot();
    points = std::move(sorted);
    return true;
}

void SyncMap::setLeadInOffsetMs(double offsetMs)
{
    if (!std::isfinite(offsetMs))
        return;
    const double clamped = std::clamp(offsetMs, -60000.0, 60000.0);
    if (std::abs(clamped - leadInOffsetMs) < 1e-6)
        return;
    pushUndoSnapshot();
    leadInOffsetMs = clamped;
}

bool SyncMap::undo()
{
    if (undoStack.empty())
        return false;
    redoStack.push_back({ points, leadInOffsetMs });
    auto prev = std::move(undoStack.back());
    undoStack.pop_back();
    points = std::move(prev.points);
    leadInOffsetMs = prev.leadInOffsetMs;
    return true;
}

bool SyncMap::redo()
{
    if (redoStack.empty())
        return false;
    undoStack.push_back({ points, leadInOffsetMs });
    auto next = std::move(redoStack.back());
    redoStack.pop_back();
    points = std::move(next.points);
    leadInOffsetMs = next.leadInOffsetMs;
    return true;
}

SyncMapValidationResult SyncMap::validate() const
{
    SyncMapValidationResult res;
    if (!std::isfinite(leadInOffsetMs))
    {
        res.ok = false;
        res.errorMessage = juce::String::fromUTF8("leadInOffsetMs no es finito.");
        return res;
    }
    res.ok = validatePointList(points, res.errorMessage);
    return res;
}

double SyncMap::barCoordinateToMediaMs(double barCoordinate) const noexcept
{
    if (!std::isfinite(barCoordinate))
        return 0.0;

    const double barDurationMs = (60000.0 / std::clamp(defaultTempoBpm, 20.0, 400.0))
                                 * static_cast<double>(std::clamp(beatsPerBar, 1, 16));

    if (points.empty())
        return std::max(0.0, barCoordinate * barDurationMs + leadInOffsetMs);

    if (points.size() == 1)
    {
        const double deltaBars = barCoordinate - points[0].scoreBarCoordinate();
        return std::max(0.0, points[0].mediaTimeMs + deltaBars * barDurationMs + leadInOffsetMs);
    }

    if (barCoordinate <= points.front().scoreBarCoordinate())
    {
        const double x0 = points[0].scoreBarCoordinate();
        const double x1 = points[1].scoreBarCoordinate();
        const double slope = (x1 > x0) ? (points[1].mediaTimeMs - points[0].mediaTimeMs) / (x1 - x0) : barDurationMs;
        return std::max(0.0, points[0].mediaTimeMs + (barCoordinate - x0) * slope + leadInOffsetMs);
    }

    if (barCoordinate >= points.back().scoreBarCoordinate())
    {
        const size_t n = points.size();
        const double x0 = points[n - 2].scoreBarCoordinate();
        const double x1 = points[n - 1].scoreBarCoordinate();
        const double slope = (x1 > x0) ? (points[n - 1].mediaTimeMs - points[n - 2].mediaTimeMs) / (x1 - x0) : barDurationMs;
        return std::max(0.0, points[n - 1].mediaTimeMs + (barCoordinate - x1) * slope + leadInOffsetMs);
    }

    for (size_t i = 0; i + 1 < points.size(); ++i)
    {
        const double x0 = points[i].scoreBarCoordinate();
        const double x1 = points[i + 1].scoreBarCoordinate();
        if (barCoordinate >= x0 && barCoordinate <= x1)
        {
            const double span = x1 - x0;
            const double t = span > 1e-9 ? (barCoordinate - x0) / span : 0.0;
            const double rawMs = points[i].mediaTimeMs + t * (points[i + 1].mediaTimeMs - points[i].mediaTimeMs);
            return std::max(0.0, rawMs + leadInOffsetMs);
        }
    }

    return std::max(0.0, points.back().mediaTimeMs + leadInOffsetMs);
}

double SyncMap::mediaMsToBarCoordinate(double mediaTimeMs) const noexcept
{
    if (!std::isfinite(mediaTimeMs))
        return 0.0;

    const double effectiveMs = mediaTimeMs - leadInOffsetMs;
    const double barDurationMs = (60000.0 / std::clamp(defaultTempoBpm, 20.0, 400.0))
                                 * static_cast<double>(std::clamp(beatsPerBar, 1, 16));

    if (points.empty())
        return std::max(0.0, effectiveMs / barDurationMs);

    if (points.size() == 1)
    {
        const double deltaMs = effectiveMs - points[0].mediaTimeMs;
        return std::max(0.0, points[0].scoreBarCoordinate() + deltaMs / barDurationMs);
    }

    if (effectiveMs <= points.front().mediaTimeMs)
    {
        const double dt = points[1].mediaTimeMs - points[0].mediaTimeMs;
        const double dx = points[1].scoreBarCoordinate() - points[0].scoreBarCoordinate();
        const double slope = dt > 1e-6 ? dx / dt : (1.0 / barDurationMs);
        return std::max(0.0, points[0].scoreBarCoordinate() + (effectiveMs - points[0].mediaTimeMs) * slope);
    }

    if (effectiveMs >= points.back().mediaTimeMs)
    {
        const size_t n = points.size();
        const double dt = points[n - 1].mediaTimeMs - points[n - 2].mediaTimeMs;
        const double dx = points[n - 1].scoreBarCoordinate() - points[n - 2].scoreBarCoordinate();
        const double slope = dt > 1e-6 ? dx / dt : (1.0 / barDurationMs);
        return std::max(0.0, points[n - 1].scoreBarCoordinate() + (effectiveMs - points[n - 1].mediaTimeMs) * slope);
    }

    for (size_t i = 0; i + 1 < points.size(); ++i)
    {
        const double t0 = points[i].mediaTimeMs;
        const double t1 = points[i + 1].mediaTimeMs;
        if (effectiveMs >= t0 && effectiveMs <= t1)
        {
            const double span = t1 - t0;
            const double alpha = span > 1e-6 ? (effectiveMs - t0) / span : 0.0;
            return std::max(0.0, points[i].scoreBarCoordinate()
                                     + alpha * (points[i + 1].scoreBarCoordinate() - points[i].scoreBarCoordinate()));
        }
    }

    return std::max(0.0, points.back().scoreBarCoordinate());
}

juce::var SyncMap::toVar() const
{
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", kCurrentSchemaVersion);
    obj->setProperty("songId", songId);
    obj->setProperty("mediaSourceKey", mediaSourceKey);
    obj->setProperty("leadInOffsetMs", leadInOffsetMs);
    obj->setProperty("defaultTempoBpm", defaultTempoBpm);
    obj->setProperty("beatsPerBar", beatsPerBar);

    juce::Array<juce::var> ptsArr;
    for (const auto& p : points)
    {
        auto po = std::make_unique<juce::DynamicObject>();
        po->setProperty("barIndex", p.barIndex);
        po->setProperty("barPosition", p.barPosition);
        po->setProperty("barOccurrence", p.barOccurrence);
        po->setProperty("mediaTimeMs", p.mediaTimeMs);
        po->setProperty("source", sourceToString(p.source));
        po->setProperty("confidence", p.confidence);
        ptsArr.add(juce::var(po.release()));
    }
    obj->setProperty("points", ptsArr);
    return juce::var(obj.release());
}

juce::String SyncMap::toJsonString() const
{
    return juce::JSON::toString(toVar(), false);
}

bool SyncMap::fromVar(const juce::var& v, SyncMap& outMap, juce::String* outError)
{
    auto* obj = v.getDynamicObject();
    if (obj == nullptr)
    {
        if (outError != nullptr) *outError = "SyncMap JSON inválido (no es un objeto).";
        return false;
    }

    const int ver = static_cast<int>(obj->getProperty("schemaVersion"));
    if (ver != kCurrentSchemaVersion)
    {
        if (outError != nullptr) *outError = "Versión de esquema SyncMap no soportada.";
        return false;
    }

    SyncMap parsed;
    parsed.schemaVersion = ver;
    parsed.songId = obj->getProperty("songId").toString();
    parsed.mediaSourceKey = obj->getProperty("mediaSourceKey").toString();
    parsed.leadInOffsetMs = static_cast<double>(obj->getProperty("leadInOffsetMs"));
    if (!std::isfinite(parsed.leadInOffsetMs))
        parsed.leadInOffsetMs = 0.0;
    const double tempo = static_cast<double>(obj->getProperty("defaultTempoBpm"));
    parsed.defaultTempoBpm = (std::isfinite(tempo) && tempo >= 20.0 && tempo <= 400.0) ? tempo : 120.0;
    const int bpb = static_cast<int>(obj->getProperty("beatsPerBar"));
    parsed.beatsPerBar = (bpb >= 1 && bpb <= 16) ? bpb : 4;

    std::vector<SyncPoint> pts;
    if (auto* arr = obj->getProperty("points").getArray())
    {
        for (const auto& item : *arr)
        {
            auto* po = item.getDynamicObject();
            if (po == nullptr) continue;
            SyncPoint p;
            p.barIndex = static_cast<int>(po->getProperty("barIndex"));
            p.barPosition = static_cast<double>(po->getProperty("barPosition"));
            p.barOccurrence = static_cast<int>(po->getProperty("barOccurrence"));
            p.mediaTimeMs = static_cast<double>(po->getProperty("mediaTimeMs"));
            p.source = stringToSource(po->getProperty("source").toString());
            p.confidence = po->hasProperty("confidence") ? static_cast<double>(po->getProperty("confidence")) : 1.0;
            pts.push_back(p);
        }
    }

    std::sort(pts.begin(), pts.end(), pointSortLess);
    juce::String err;
    if (!validatePointList(pts, err))
    {
        if (outError != nullptr) *outError = err;
        return false;
    }

    parsed.points = std::move(pts);
    outMap = std::move(parsed);
    return true;
}

bool SyncMap::fromJsonString(const juce::String& json, SyncMap& outMap, juce::String* outError)
{
    juce::var parsed;
    const auto result = juce::JSON::parse(json, parsed);
    if (result.failed())
    {
        if (outError != nullptr) *outError = result.getErrorMessage();
        return false;
    }
    return fromVar(parsed, outMap, outError);
}

juce::String SyncMap::toAlphaTabFlatSyncPointsJson() const
{
    juce::Array<juce::var> arr;
    for (const auto& p : points)
    {
        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty("barIndex", p.barIndex);
        obj->setProperty("barOccurence", p.barOccurrence); // alphaTab 1.9.0 exact spelling
        obj->setProperty("barPosition", p.barPosition);
        obj->setProperty("millisecondOffset", std::max(0.0, p.mediaTimeMs + leadInOffsetMs));
        arr.add(juce::var(obj.release()));
    }
    return juce::JSON::toString(juce::var(arr), true);
}

} // namespace omnitube::omnitabs
