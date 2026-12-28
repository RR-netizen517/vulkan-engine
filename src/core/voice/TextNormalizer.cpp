#include "src/core/voice/TextNormalizer.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <vector>

namespace {

bool isWordChar(unsigned char c) {
    return std::isalnum(c) || c >= 0x80 || c == '\'' || c == '-';
}

std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string replaceWord(const std::string& text, const std::string& from,
                        const std::string& to) {
    std::string out;
    out.reserve(text.size());
    size_t i = 0;
    while (i < text.size()) {
        const bool boundaryBefore =
            i == 0 || !isWordChar(static_cast<unsigned char>(text[i - 1]));
        if (boundaryBefore && text.compare(i, from.size(), from) == 0) {
            const size_t end = i + from.size();
            const bool boundaryAfter =
                end >= text.size() ||
                !isWordChar(static_cast<unsigned char>(text[end]));
            if (boundaryAfter) {
                out += to;
                i = end;
                continue;
            }
        }
        out.push_back(text[i++]);
    }
    return out;
}

const char* const kOnesEn[] = {"zero", "one", "two", "three", "four",
                               "five", "six", "seven", "eight", "nine",
                               "ten", "eleven", "twelve", "thirteen",
                               "fourteen", "fifteen", "sixteen",
                               "seventeen", "eighteen", "nineteen"};
const char* const kTensEn[] = {"", "", "twenty", "thirty", "forty",
                               "fifty", "sixty", "seventy", "eighty",
                               "ninety"};
const char* const kOnesPt[] = {"zero", "um", "dois", "três", "quatro",
                               "cinco", "seis", "sete", "oito", "nove",
                               "dez", "onze", "doze", "treze", "catorze",
                               "quinze", "dezasseis", "dezassete",
                               "dezoito", "dezanove"};
const char* const kTensPt[] = {"", "", "vinte", "trinta", "quarenta",
                               "cinquenta", "sessenta", "setenta",
                               "oitenta", "noventa"};
const char* const kHundredsPt[] = {"", "cem", "duzentos", "trezentos",
                                   "quatrocentos", "quinhentos",
                                   "seiscentos", "setecentos",
                                   "oitocentos", "novecentos"};

std::string belowThousandEn(int n) {
    std::string out;
    if (n >= 100) {
        out = std::string(kOnesEn[n / 100]) + " hundred";
        n %= 100;
        if (n > 0) out += " ";
    }
    if (n >= 20) {
        out += kTensEn[n / 10];
        if (n % 10 > 0) out += std::string(" ") + kOnesEn[n % 10];
    } else if (n > 0) {
        out += kOnesEn[n];
    }
    return out;
}

std::string belowThousandPt(int n) {
    std::string out;
    if (n == 100) return "cem";
    if (n > 100) {
        out = kHundredsPt[n / 100];
        n %= 100;
        if (n > 0) out += " e ";
    }
    if (n >= 20) {
        out += kTensPt[n / 10];
        if (n % 10 > 0) out += std::string(" e ") + kOnesPt[n % 10];
    } else if (n > 0) {
        out += kOnesPt[n];
    }
    return out;
}

std::string numberToWordsImpl(long long value, const std::string& language) {
    if (value == 0) return language == "pt" ? "zero" : "zero";
    const bool pt = language.rfind("pt", 0) == 0;
    if (value < 0) return (pt ? "menos " : "minus ") +
                          numberToWordsImpl(-value, language);
    if (value < 1000)
        return pt ? belowThousandPt(static_cast<int>(value))
                  : belowThousandEn(static_cast<int>(value));
    if (value < 1000000) {
        const long long thousands = value / 1000;
        const long long rest = value % 1000;
        std::string out = pt ? belowThousandPt(static_cast<int>(thousands))
                             : belowThousandEn(static_cast<int>(thousands));
        out += pt ? (thousands == 1 ? " mil" : " mil") : " thousand";
        if (rest > 0) out += (pt ? " e " : " ") +
            (pt ? belowThousandPt(static_cast<int>(rest))
                : belowThousandEn(static_cast<int>(rest)));
        return out;
    }
    if (value < 1000000000LL) {
        const long long millions = value / 1000000;
        const long long rest = value % 1000000;
        std::string out = pt ? belowThousandPt(static_cast<int>(millions))
                             : belowThousandEn(static_cast<int>(millions));
        out += pt ? (millions == 1 ? " milhão" : " milhões")
                  : (millions == 1 ? " million" : " million");
        if (rest > 0) out += (pt ? " e " : " ") +
            numberToWordsImpl(rest, language);
        return out;
    }
    return std::to_string(value);
}

std::string expandNumbers(const std::string& text, const std::string& language) {
    std::string out;
    out.reserve(text.size() + 32);
    size_t i = 0;
    while (i < text.size()) {
        if (std::isdigit(static_cast<unsigned char>(text[i]))) {
            size_t j = i;
            while (j < text.size() &&
                   std::isdigit(static_cast<unsigned char>(text[j])))
                ++j;
            // Decimal number: read integer and fractional digits separately.
            long long value = 0;
            for (size_t k = i; k < j; ++k)
                value = value * 10 + (text[k] - '0');
            out += numberToWordsImpl(value, language);
            if (j < text.size() && text[j] == '.' && j + 1 < text.size() &&
                std::isdigit(static_cast<unsigned char>(text[j + 1]))) {
                out += language.rfind("pt", 0) == 0 ? " vírgula " : " point ";
                ++j;
                size_t k = j;
                while (k < text.size() &&
                       std::isdigit(static_cast<unsigned char>(text[k])))
                    ++k;
                for (size_t d = j; d < k; ++d)
                    out += std::string(numberToWordsImpl(text[d] - '0',
                                                         language)) + " ";
                j = k;
            }
            i = j;
            continue;
        }
        out.push_back(text[i++]);
    }
    return out;
}

}  // namespace

std::string TextNormalizer::numberToWords(long long value,
                                          const std::string& language) {
    return numberToWordsImpl(value, language);
}

std::string TextNormalizer::expandAbbreviations(const std::string& text,
                                                const std::string& language) {
    std::string out = text;
    const bool pt = language.rfind("pt", 0) == 0;
    if (pt) {
        out = replaceWord(out, "Sr.", "senhor");
        out = replaceWord(out, "Sra.", "senhora");
        out = replaceWord(out, "Dr.", "doutor");
        out = replaceWord(out, "Dra.", "doutora");
        out = replaceWord(out, "Prof.", "professor");
        out = replaceWord(out, "etc.", "etcétera");
        out = replaceWord(out, "p.ex.", "por exemplo");
        out = replaceWord(out, "n.º", "número");
    } else {
        out = replaceWord(out, "Mr.", "mister");
        out = replaceWord(out, "Mrs.", "missus");
        out = replaceWord(out, "Ms.", "miss");
        out = replaceWord(out, "Dr.", "doctor");
        out = replaceWord(out, "Prof.", "professor");
        out = replaceWord(out, "St.", "saint");
        out = replaceWord(out, "vs.", "versus");
        out = replaceWord(out, "etc.", "et cetera");
        out = replaceWord(out, "e.g.", "for example");
        out = replaceWord(out, "i.e.", "that is");
        out = replaceWord(out, "No.", "number");
    }
    return out;
}

bool TextNormalizer::normalize(const std::string& text,
                               const std::string& language,
                               float pauseDuration, NormalizedText& out,
                               std::string* error) {
    out = NormalizedText{};
    out.original = text;
    out.language = language.empty() ? "en" : language;
    if (text.empty()) {
        if (error) *error = "text is empty";
        return false;
    }
    const float pause = std::isfinite(pauseDuration)
        ? std::clamp(pauseDuration, 0.0f, 1.5f) : 0.35f;
    std::string expanded = expandAbbreviations(text, out.language);
    expanded = expandNumbers(expanded, out.language);

    // Collapse whitespace and normalize newlines to sentence boundaries.
    std::string cleaned;
    cleaned.reserve(expanded.size());
    bool lastSpace = true;
    for (char c : expanded) {
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!lastSpace) cleaned.push_back(' ');
            lastSpace = true;
        } else {
            cleaned.push_back(c);
            lastSpace = false;
        }
    }
    cleaned = trim(cleaned);
    if (cleaned.empty()) {
        if (error) *error = "text is empty after normalization";
        return false;
    }
    out.normalized = cleaned;

    // Split into sentences on . ! ? and newline-equivalent boundaries.
    std::string sentence;
    auto flushSentence = [&]() {
        sentence = trim(sentence);
        if (!sentence.empty()) out.sentences.push_back(sentence);
        sentence.clear();
    };
    for (size_t i = 0; i < cleaned.size(); ++i) {
        const char c = cleaned[i];
        sentence.push_back(c);
        if (c == '.' || c == '!' || c == '?') {
            // Keep decimals and common abbreviations together.
            const bool decimal = c == '.' && i > 0 && i + 1 < cleaned.size() &&
                std::isdigit(static_cast<unsigned char>(cleaned[i - 1])) &&
                std::isdigit(static_cast<unsigned char>(cleaned[i + 1]));
            if (!decimal) flushSentence();
        }
    }
    flushSentence();
    if (out.sentences.empty()) out.sentences.push_back(cleaned);

    // Word segmentation with punctuation-aware pauses.
    std::string word;
    auto flushWord = [&](double pauseAfter) {
        if (!word.empty()) {
            out.words.push_back(word);
            out.wordPauses.push_back(pauseAfter);
            word.clear();
        }
    };
    for (size_t i = 0; i < cleaned.size(); ++i) {
        const char c = cleaned[i];
        if (isWordChar(static_cast<unsigned char>(c))) {
            word.push_back(c);
            continue;
        }
        double pauseAfter = 0.0;
        if (c == ',') pauseAfter = 0.45 * pause;
        else if (c == ';' || c == ':') pauseAfter = 0.70 * pause;
        else if (c == '.' || c == '!' || c == '?')
            pauseAfter = (c == '!' || c == '?') ? 1.10 * pause : 1.00 * pause;
        else if (c == '-') pauseAfter = 0.25 * pause;
        if (!word.empty()) flushWord(pauseAfter);
        else if (pauseAfter > 0.0 && !out.wordPauses.empty())
            out.wordPauses.back() = std::max(out.wordPauses.back(), pauseAfter);
    }
    flushWord(0.0);
    if (out.words.empty()) {
        if (error) *error = "text contains no words";
        return false;
    }
    // Sentence pauses: one entry per sentence, derived from its final mark.
    for (const std::string& s : out.sentences) {
        double p = pause;
        if (!s.empty() && (s.back() == '!' || s.back() == '?')) p *= 1.1;
        out.sentencePauses.push_back(p);
    }
    return true;
}
