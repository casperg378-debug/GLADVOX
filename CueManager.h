#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace gladvox
{
struct CueEvent
{
    double timeSec = 0.0;
    std::string label;
    std::string lyricPrompt;
    std::string action; // e.g. "DRY", "PHONE", "HARM", "CHOIR [F4]"
    bool triggered = false;
};

/**
 * Auto-Cue OLED Timeline & .gladcue song preset serializer.
 */
class CueManager
{
public:
    CueManager()
    {
        loadDefaultDemoCues();
    }

    void loadDefaultDemoCues()
    {
        cues = {
            {  8.0, "DRY / MC",    "intro ngobrol...",          "DRY",        false },
            { 28.0, "PHONE",       "lampu kota mulai...",       "PHONE",      false },
            { 60.0, "HARM",        "reff masuk harmon...",      "HARM",       false },
            { 92.5, "CHOIR [F4]",  "isih tak kangeni...",       "CHOIR [F4]", false }
        };
        currentTimeSec = 0.0;
        playing = false;
    }

    void play() noexcept  { playing = true; }
    void pause() noexcept { playing = false; }
    void togglePlay() noexcept { playing = !playing; }

    void reset() noexcept
    {
        playing = false;
        currentTimeSec = 0.0;
        for (auto& c : cues)
            c.triggered = false;
    }

    bool isPlaying() const noexcept { return playing; }
    double getCurrentTimeSec() const noexcept { return currentTimeSec; }
    const std::vector<CueEvent>& getCues() const noexcept { return cues; }

    /** Advances clock and returns any cue newly crossed on this tick. */
    std::vector<CueEvent> advance(double deltaSec)
    {
        std::vector<CueEvent> fired;
        if (!playing || deltaSec <= 0.0)
            return fired;

        currentTimeSec += deltaSec;
        for (auto& c : cues)
        {
            if (!c.triggered && currentTimeSec >= c.timeSec)
            {
                c.triggered = true;
                fired.push_back(c);
            }
        }
        return fired;
    }

    std::string getFormattedClock() const
    {
        const int totalTenths = static_cast<int>(std::max(0.0, currentTimeSec) * 10.0);
        const int minutes = totalTenths / 600;
        const int seconds = (totalTenths / 10) % 60;
        const int tenths  = totalTenths % 10;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%02d:%02d.%d", minutes, seconds, tenths);
        return buf;
    }

    std::string getNextCueBanner() const
    {
        for (const auto& c : cues)
        {
            if (!c.triggered && c.timeSec >= currentTimeSec)
            {
                const int eta = std::max(0, static_cast<int>(std::ceil(c.timeSec - currentTimeSec)));
                const int mm = eta / 60;
                const int ss = eta % 60;
                char buf[160];
                std::snprintf(buf, sizeof(buf), "NEXT: \"%s\" -> %s in %02d:%02d",
                              c.lyricPrompt.c_str(), c.action.c_str(), mm, ss);
                return buf;
            }
        }
        return "ALL CUES COMPLETED";
    }

    bool saveToFile(const std::string& path) const
    {
        std::ofstream out(path);
        if (!out.is_open())
            return false;
        out << "# GLADVOX .gladcue v0.2.0\n";
        for (const auto& c : cues)
            out << c.timeSec << "|" << c.label << "|" << c.lyricPrompt << "|" << c.action << "\n";
        return true;
    }

    bool loadFromFile(const std::string& path)
    {
        std::ifstream in(path);
        if (!in.is_open())
            return false;
        std::vector<CueEvent> parsed;
        std::string line;
        while (std::getline(in, line))
        {
            if (line.empty() || line[0] == '#')
                continue;
            std::stringstream ss(line);
            std::string tStr, lbl, lyr, act;
            if (std::getline(ss, tStr, '|') &&
                std::getline(ss, lbl, '|') &&
                std::getline(ss, lyr, '|') &&
                std::getline(ss, act))
            {
                CueEvent e;
                e.timeSec = std::stod(tStr);
                e.label = lbl;
                e.lyricPrompt = lyr;
                e.action = act;
                parsed.push_back(std::move(e));
            }
        }
        if (parsed.empty())
            return false;
        cues = std::move(parsed);
        std::sort(cues.begin(), cues.end(), [](const CueEvent& a, const CueEvent& b) {
            return a.timeSec < b.timeSec;
        });
        reset();
        return true;
    }

private:
    std::vector<CueEvent> cues;
    double currentTimeSec = 0.0;
    bool playing = false;
};

} // namespace gladvox
