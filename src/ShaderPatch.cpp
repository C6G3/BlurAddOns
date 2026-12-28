#include "ShaderPatch.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <string_view>

namespace addon {
namespace {

using Word = std::uint32_t;

constexpr Word kPixelShader3 = 0xFFFF0300, kEnd = 0x0000FFFF;
enum Opcode : Word {
    kMov = 1, kAdd = 2, kMad = 4, kMul = 5, kRcp = 6, kRsq = 7, kDp3 = 8, kMax = 11, kDcl = 31, kCrs = 33, kNrm = 36, kDefB = 47, kDefI = 48, kDef = 81,
    kDsx = 91, kDsy = 92, kComment = 0xFFFE
};
enum RegisterType : Word { kTemporary = 0, kInput = 1, kConstant = 2 };
enum Usage : Word { kTexcoord = 5, kColor = 10 };
enum Mask : Word { kX = 1, kY = 2, kZ = 4, kW = 8, kXyz = 7 };
enum Swizzle : Word { kAll = 0xE4, kXxxx = 0x00, kYyyy = 0x55, kZzzz = 0xAA, kWwww = 0xFF };
enum Modifier : Word { kAsIs = 0, kMinus = 1, kWithoutSign = 11 };

Word opcodeOf(Word instruction) { return instruction & 0xFFFF; }
/// How many words come after this one.
std::size_t lengthOf(Word instruction) { return opcodeOf(instruction) == kComment ? instruction >> 16 & 0x7FFF : instruction >> 24 & 0xF; }

Word typeOf(Word parameter) { return (parameter >> 28 & 7) | (parameter >> 8 & 0x18); }
Word numberOf(Word parameter) { return parameter & 0x7FF; }
Word nameOf(RegisterType type, Word number) { return 0x80000000 | (static_cast<Word>(type) & 7) << 28 | (static_cast<Word>(type) & 0x18) << 8 | number; }

/// A register, as an instruction names it.
struct Register {
    RegisterType type = kTemporary;
    Word number = 0;

    Word into(Word mask, bool isClamped = false) const { return nameOf(type, number) | mask << 16 | (isClamped ? 1u << 20 : 0); }
    Word from(Word swizzle = kAll, Modifier modifier = kAsIs) const { return nameOf(type, number) | swizzle << 16 | static_cast<Word>(modifier) << 24; }
};

/// What a shader gets for each pixel.
struct Input {
    Register at;
    Word mask = 0;
};

/// What one has to know of a shader before one can change it.
struct Anatomy {
    std::optional<Input> texcoord[16], color;
    Word temporaries = 0;            ///< the first free one
    Word constants = 0;
    std::size_t begins = 0;          ///< the first instruction that computes something
    bool isLit = false;              ///< it works with the game's light
    bool isOfCar = false;
    bool isGlass = false;
};

/// Everything a compiler has written down about the names of the constants is in the comments.
bool hasName(std::span<const Word> comment, std::string_view name)
{
    const std::string_view text(reinterpret_cast<const char*>(comment.data()), comment.size_bytes());
    return text.find(name) != std::string_view::npos;
}

std::optional<Anatomy> anatomyOf(std::span<const Word> shader)
{
    if (shader.empty() || shader[0] != kPixelShader3)
        return std::nullopt;
    Anatomy found;
    for (std::size_t at = 1; at < shader.size() && shader[at] != kEnd; at += 1 + lengthOf(shader[at])) {
        const Word opcode = opcodeOf(shader[at]);
        const std::size_t length = lengthOf(shader[at]);
        if (at + length >= shader.size())
            return std::nullopt; // cut off
        const std::span<const Word> words = shader.subspan(at + 1, length);
        if (opcode == kComment) {
            found.isLit = found.isLit || hasName(words, "g_LightingInfo");
            found.isOfCar = found.isOfCar || hasName(words, "g_VehiclePixParams");
            found.isGlass = found.isGlass || hasName(words, "g_vRenderSettings");
            continue;
        }
        if (opcode == kDcl) {
            const Word usage = words[0] & 0x1F, index = words[0] >> 16 & 0xF;
            const Input input{{kInput, numberOf(words[1])}, words[1] >> 16 & 0xF};
            if (typeOf(words[1]) == kInput && usage == kTexcoord)
                found.texcoord[index] = input;
            if (typeOf(words[1]) == kInput && usage == kColor && index == 0)
                found.color = input;
            continue;
        }
        const bool isDefinition = opcode == kDef || opcode == kDefI || opcode == kDefB;
        if (!isDefinition && found.begins == 0)
            found.begins = at;
        for (const Word parameter : isDefinition ? words.first(1) : words) {
            if (typeOf(parameter) == kTemporary)
                found.temporaries = std::max(found.temporaries, numberOf(parameter) + 1);
            if (typeOf(parameter) == kConstant)
                found.constants = std::max(found.constants, numberOf(parameter) + 1);
        }
    }
    return found.begins != 0 ? std::optional(found) : std::nullopt;
}

class Writer {
public:
    void write(Opcode opcode, std::initializer_list<Word> parameters)
    {
        m_words.push_back(static_cast<Word>(opcode) | static_cast<Word>(parameters.size()) << 24);
        m_words.insert(m_words.end(), parameters);
    }
    void define(Register constant, float x, float y, float z, float w)
    {
        write(kDef, {constant.into(kXyz | kW), std::bit_cast<Word>(x), std::bit_cast<Word>(y), std::bit_cast<Word>(z), std::bit_cast<Word>(w)});
    }
    const std::vector<Word>& words() const { return m_words; }

private:
    std::vector<Word> m_words;
};

/// The light of all lamps at one place. (An instruction can read one constant register only.)
class Lamps {
public:
    /// The first of these temporary registers is where the place has to be, the second which way it faces; the third gets the light.
    Lamps(Writer& writer, Word temporaries, Word constants) : m(writer), place{kTemporary, temporaries}, facing{kTemporary, temporaries + 1}, light{kTemporary, temporaries + 2},
          way{kTemporary, temporaries + 3}, work{kTemporary, temporaries + 4}, few{kConstant, constants}, more{kConstant, constants + 1} {}

    static constexpr Word kTemporaries = 5, kConstants = 2;

    void define()
    {
        m.define(few, 5, 0.3f, 0.8f, 0.2f);
        m.define(more, 4, 1, -2, 3);
    }

    /// isSure: the facing is right. Otherwise it may just as well be the other way round.
    void add(std::size_t lamp, bool isSure)
    {
        const Register at{kConstant, static_cast<Word>(LampRegisters::kFirst + 3 * lamp)}, aim{kConstant, at.number + 1}, colour{kConstant, at.number + 2};
        // The way to the lamp, and its length squared.
        m.write(kAdd, {way.into(kXyz), at.from(), place.from(kAll, kMinus)});
        m.write(kDp3, {way.into(kW), way.from(), way.from()});
        m.write(kRsq, {work.into(kX), way.from(kWwww)});
        m.write(kMul, {way.into(kXyz), way.from(), work.from(kXxxx)});
        // Is it inside the cone? 0 at its edge, 1 in the middle, and soft in between.
        m.write(kDp3, {work.into(kY), way.from(kAll, kMinus), aim.from()});
        m.write(kAdd, {work.into(kY), work.from(kYyyy), aim.from(kWwww, kMinus)});
        m.write(kMul, {work.into(kY, true), work.from(kYyyy), colour.from(kWwww)});
        m.write(kMad, {work.into(kZ), work.from(kYyyy), more.from(kZzzz), more.from(kWwww)});
        m.write(kMul, {work.into(kY), work.from(kYyyy), work.from(kYyyy)});
        m.write(kMul, {work.into(kY), work.from(kYyyy), work.from(kZzzz)});
        // The farther away, the less arrives, and at the end of its reach nothing.
        m.write(kMul, {work.into(kZ), way.from(kWwww), at.from(kWwww)});
        m.write(kMul, {work.into(kZ), work.from(kZzzz), work.from(kZzzz)});
        m.write(kAdd, {work.into(kZ, true), work.from(kZzzz, kMinus), more.from(kYyyy)});
        m.write(kMul, {work.into(kZ), work.from(kZzzz), work.from(kZzzz)});
        m.write(kMad, {work.into(kW), way.from(kWwww), few.from(kXxxx), few.from(kYyyy)});
        m.write(kRcp, {work.into(kW), work.from(kWwww)});
        m.write(kMul, {work.into(kZ), work.from(kZzzz), work.from(kWwww)});
        // What faces the lamp gets most of it. A little goes to its sides, out of the cone.
        const Modifier sign = isSure ? kAsIs : kWithoutSign;
        m.write(kDp3, {way.into(kW), facing.from(), way.from()});
        m.write(kMad, {work.into(kW, true), way.from(kWwww, sign), few.from(kZzzz), few.from(kWwww)});
        m.write(kMul, {work.into(kY), work.from(kYyyy), work.from(kWwww)});
        m.write(kMov, {work.into(kW, true), way.from(kWwww, sign)});
        m.write(kMul, {work.into(kW), work.from(kWwww), few.from(kYyyy)});
        m.write(kMad, {work.into(kY), work.from(kYyyy), more.from(kXxxx), work.from(kWwww)});
        m.write(kMul, {work.into(kY), work.from(kYyyy), work.from(kZzzz)});
        if (lamp == 0)
            m.write(kMul, {light.into(kXyz), colour.from(), work.from(kYyyy)});
        else
            m.write(kMad, {light.into(kXyz), colour.from(), work.from(kYyyy), light.from()});
    }

    Writer& m;
    const Register place, facing, light, way, work, few, more;
};

} // namespace

std::optional<std::vector<Word>> withLamps(std::span<const Word> shader, std::size_t count)
{
    constexpr Word kLastTemporary = 31, kLastConstant = 223;
    constexpr Register kBakedColour{kConstant, 14}, kIntensities{kConstant, 16}; // of g_LightingInfo
    constexpr Register kEye{kConstant, LampRegisters::kFirst + 3 * kMostLamps};
    const std::optional<Anatomy> found = anatomyOf(shader);
    if (!found || !found->isLit || found->constants > LampRegisters::kFirst || found->temporaries + Lamps::kTemporaries > kLastTemporary)
        return std::nullopt;
    const std::optional<Input>* const texcoord = found->texcoord;
    // A car: which way it faces, where it is in the world, and the light that arrives there. The matt materials don't know the first. Its glass stays clear.
    const bool isCar = found->isOfCar && !found->isGlass && texcoord[2] && texcoord[4] && !found->color;
    // A driver: his light is a colour, as its square root; and he knows where he is from the eye.
    const bool isDriver = !found->isOfCar && found->color && texcoord[1] && texcoord[2] && texcoord[4] && texcoord[5];
    if (!isCar && !isDriver)
        return std::nullopt;

    Writer writer;
    Lamps lamps(writer, found->temporaries, kLastConstant + 1 - Lamps::kConstants);
    const Input arrives = isCar ? *texcoord[4] : *found->color;
    const Register all{kTemporary, found->temporaries + Lamps::kTemporaries};
    const std::optional<Input> facing = isCar ? texcoord[0] : texcoord[1];
    lamps.define();
    if (isCar)
        writer.write(kMov, {lamps.place.into(kXyz), texcoord[2]->at.from()});
    else
        writer.write(kAdd, {lamps.place.into(kXyz), texcoord[2]->at.from(), kEye.from()});
    if (facing) {
        writer.write(kNrm, {lamps.facing.into(kXyz), facing->at.from()});
    } else { // from the places of the pixels beside this one
        writer.write(kDsx, {lamps.way.into(kXyz), lamps.place.from()});
        writer.write(kDsy, {lamps.work.into(kXyz), lamps.place.from()});
        writer.write(kCrs, {lamps.light.into(kXyz), lamps.way.from(), lamps.work.from()});
        writer.write(kNrm, {lamps.facing.into(kXyz), lamps.light.from()});
    }
    for (std::size_t lamp = 0; lamp < std::clamp<std::size_t>(count, 1, kMostLamps); ++lamp)
        lamps.add(lamp, facing.has_value());

    const Register& light = lamps.light;
    const Register& work = lamps.work;
    constexpr std::pair<Word, Word> kEach[] = {{kX, kXxxx}, {kY, kYyyy}, {kZ, kZzzz}};
    if (isCar) { // the shader multiplies it with these two later
        writer.write(kMov, {work.into(kXyz), kBakedColour.from()});
        writer.write(kMul, {work.into(kXyz), work.from(), kIntensities.from(kXxxx)});
        writer.write(kMax, {work.into(kXyz), work.from(), kEye.from(kWwww)});
        for (const auto& [mask, swizzle] : kEach)
            writer.write(kRcp, {all.into(mask), work.from(swizzle)});
        writer.write(kMad, {all.into(kXyz), light.from(), all.from(), arrives.at.from()});
    } else { // the shader squares it later
        writer.write(kMad, {light.into(kXyz), arrives.at.from(), arrives.at.from(), light.from()});
        writer.write(kMax, {light.into(kXyz), light.from(), kEye.from(kWwww)});
        for (const auto& [mask, swizzle] : kEach)
            writer.write(kRsq, {work.into(mask), light.from(swizzle)});
        writer.write(kMul, {all.into(kXyz), light.from(), work.from()});
    }
    if ((arrives.mask & kW) != 0)
        writer.write(kMov, {all.into(kW), arrives.at.from(kWwww)});

    // The old instructions take that in the place of what has arrived.
    std::vector<Word> made(shader.begin(), shader.begin() + static_cast<std::ptrdiff_t>(found->begins));
    made.insert(made.end(), writer.words().begin(), writer.words().end());
    for (std::size_t at = found->begins; at < shader.size(); at += 1 + lengthOf(shader[at])) {
        made.push_back(shader[at]);
        if (shader[at] == kEnd)
            break;
        const bool isComment = opcodeOf(shader[at]) == kComment;
        for (Word word : shader.subspan(at + 1, lengthOf(shader[at]))) {
            constexpr Word kWhich = 0x70001FFF; // type and number of a register
            if (!isComment && (word & kWhich) == (nameOf(kInput, arrives.at.number) & kWhich))
                word = (word & ~kWhich) | (nameOf(kTemporary, all.number) & kWhich);
            made.push_back(word);
        }
    }
    return made;
}

} // namespace addon
