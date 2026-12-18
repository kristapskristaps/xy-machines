#include <opxy/extension.hpp>

namespace opxy { namespace extensions { namespace roll {
namespace {
constexpr const char* moods[] = {
    "ash", "dim", "dry", "low", "raw", "tin", "cold", "dead",
    "dull", "dusk", "gray", "iron", "late", "pale", "void", "worn",
};
constexpr const char* sounds[] = {
    "air", "hum", "tap", "pit", "fog", "gap", "room", "wire",
    "hiss", "dust", "coil", "tone", "grit", "tape", "vent", "wash",
};

bool project_date, sample_date;
u32 cursor;

void append(NameDraft& draft, const char* text) {
    while (*text && draft.length < name_capacity) draft.text[draft.length++] = *text++;
}

void pair(NameDraft& draft, u32 value) {
    draft.text[draft.length++] = '0' + value / 10;
    draft.text[draft.length++] = '0' + value % 10;
}

u32 length(const char* text) {
    u32 count = 0;
    while (*text++) ++count;
    return count;
}

bool same(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

bool separator(char c) {
    return c == ' ' || c == '_' || c == '-' || c == '.';
}

// Carry a filename pitch token forward when it has its own word.
void pitch_token(const char* draft, char (&token)[4]) {
    for (const char* start = draft; *start; ++start) {
        if (start != draft && !separator(start[-1])) continue;
        const char note = *start | 32;
        if (note < 'a' || note > 'g') continue;
        const char* end = start + 1;
        if (*end == '#') ++end;
        if (*end < '0' || *end > '9') continue;
        ++end;
        if (*end && !separator(*end)) continue;
        for (u32 i = 0; start + i != end; ++i) token[i] = start[i];
        return;
    }
}

NameDraft name(const NameRequest& request) {
    const bool project = request.target == NameTarget::project;
    bool& use_date = project ? project_date : sample_date;
    const auto& date = request.date;
    const bool date_valid = date.year && date.month >= 1 && date.month <= 12 && date.day >= 1 && date.day <= 31;
    NameFeedback feedback = NameFeedback::none;
    if (request.command == NameCommand::toggle_date) {
        if (!use_date && !date_valid) return {{}, 0, NameFeedback::date_unavailable};
        use_date = !use_date;
        feedback = use_date ? NameFeedback::date_on : NameFeedback::date_off;
    }

    char pitch[4] = {};
    if (!project) pitch_token(request.draft, pitch);
    const bool dated = use_date && date_valid;
    const bool short_name = dated && pitch[0];
    if (!cursor) cursor = (request.entropy & 255u) + 1;
    for (u32 attempt = 0; attempt < 256; ++attempt) {
        // Odd stride visits every pair before repeating.
        const u32 index = cursor & 255u;
        cursor += 109;
        const char* mood = moods[index >> 4];
        const char* sound = sounds[index & 15u];
        // Leave the last editor position free on dated rolls. Budget the
        // complete name before writing so neither words nor pitches get cut.
        const u32 size = (dated ? 7u : 0u) + (short_name ? 0u : length(mood) + 1)
                       + length(sound) + (pitch[0] ? 1 + length(pitch) : 0u);
        if (size > name_capacity - (dated ? 1u : 0u)) continue;

        NameDraft draft = {};
        draft.feedback = feedback;
        if (dated) {
            pair(draft, date.year % 100);
            pair(draft, date.month);
            pair(draft, date.day);
            append(draft, " ");
        }
        if (!short_name) {
            append(draft, mood);
            append(draft, " ");
        }
        append(draft, sound);
        if (pitch[0]) {
            append(draft, " ");
            append(draft, pitch);
        }
        if (!same(draft.text, request.draft)) return draft;
    }
    return {};
}
}

extern constexpr Hooks hooks = Hooks().with_name_editor_command(name);
}}}
