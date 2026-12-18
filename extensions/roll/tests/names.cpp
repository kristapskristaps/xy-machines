#include "../extension.cpp"

using namespace opxy::extensions;

int main() {
    NameRequest request{ NameTarget::project, NameCommand::suggest, "", {2026, 12, 10}, 42 };
    const auto suggest = roll::hooks.name_editor_command;
    const auto first = suggest(request);
    if (!first.length || first.length > name_capacity || first.text[0] < 'a') return 1;
    request.draft = first.text;
    const auto second = suggest(request);
    if (roll::same(first.text, second.text)) return 2;

    request.command = NameCommand::toggle_date;
    const auto dated = suggest(request);
    const char prefix[] = "261210 ";
    for (opxy::u32 i = 0; prefix[i]; ++i) if (dated.text[i] != prefix[i]) return 3;
    if (dated.length > name_capacity || dated.text[dated.length] || dated.feedback != NameFeedback::date_on) return 4;

    // Check every initial word pair, including pairs that used to fill
    // all 15 editor positions and leave no headroom on confirmation.
    request.command = NameCommand::suggest;
    for (opxy::u32 i = 1; i <= 256; ++i) {
        roll::cursor = i;
        const auto title = suggest(request);
        if (!title.length || title.length > 14 || title.text[title.length] ||
            roll::length(title.text) != title.length) return 10;
        for (opxy::u32 j = 0; prefix[j]; ++j) if (title.text[j] != prefix[j]) return 11;
    }

    request.target = NameTarget::sample;
    request.command = NameCommand::suggest;
    request.draft = "source F#3";
    const auto sample = suggest(request);
    if (sample.length < 5 || sample.text[0] < 'a' ||
        !roll::same(sample.text + sample.length - 4, " F#3")) return 5;

    request.command = NameCommand::toggle_date;
    const auto dated_sample = suggest(request);
    if (dated_sample.feedback != NameFeedback::date_on || dated_sample.length > name_capacity ||
        dated_sample.length < 11 || !roll::same(dated_sample.text + dated_sample.length - 4, " F#3")) return 8;
    for (opxy::u32 i = 0; prefix[i]; ++i) if (dated_sample.text[i] != prefix[i]) return 9;

    request.command = NameCommand::suggest;
    const char* inputs[] = {"kick", "bass A3", "tone F#3"};
    const char* endings[] = {"", " A3", " F#3"};
    for (opxy::u32 i = 0; i < 3; ++i) {
        request.draft = inputs[i];
        for (opxy::u32 seed = 1; seed <= 256; ++seed) {
            roll::cursor = seed;
            const auto draft = suggest(request);
            const auto suffix = roll::length(endings[i]);
            if (draft.length < 10 || draft.length > 14 || draft.text[draft.length] ||
                !roll::same(draft.text + draft.length - suffix, endings[i])) return 12;
        }
    }

    request.target = NameTarget::project;
    request.command = NameCommand::toggle_date;
    const auto undated = suggest(request);
    if (undated.text[0] < 'a' || undated.feedback != NameFeedback::date_off) return 6;

    request.date = {};
    const auto unavailable = suggest(request);
    if (unavailable.length || unavailable.feedback != NameFeedback::date_unavailable) return 7;
    return 0;
}
