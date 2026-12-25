#include "qsim/formula.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <stdexcept>

namespace qsim {
namespace {
class Reader {
public:
    Reader(const std::string& text, const std::vector<double>& values) : text_(text), values_(values) {}

    double all() {
        const double v = sum();
        if (peek()) fail();
        return v;
    }

private:
    [[noreturn]] void fail() const { throw std::invalid_argument("Can't read the angle " + text_); }

    char peek() {
        while (at_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[at_]))) ++at_;
        return at_ < text_.size() ? text_[at_] : '\0';
    }
    bool take(const char* sign) {
        peek();
        const std::string s = sign;
        if (text_.compare(at_, s.size(), s) != 0) return false;
        at_ += s.size();
        return true;
    }

    double sum() {
        double v = product();
        for (;;) {
            if (take("+")) v += product();
            else if (take("-")) v -= product();
            else return v;
        }
    }
    double product() {
        double v = sign();
        for (;;) {
            if (peek() == '*' && text_.compare(at_, 2, "**") != 0) {
                ++at_;
                v *= sign();
            } else if (take("/")) v /= sign();
            else return v;
        }
    }
    double sign() {
        if (++depth_ > 100) fail();
        const double v = take("-") ? -sign() : take("+") ? sign() : power();
        --depth_;
        return v;
    }
    double power() {
        const double base = atom();
        return take("**") ? std::pow(base, sign()) : base;
    }
    double atom() {
        const char c = peek();
        if (take("(")) {
            const double v = sum();
            if (!take(")")) fail();
            return v;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
            char* end = nullptr;
            const double v = std::strtod(text_.c_str() + at_, &end);
            at_ = static_cast<std::size_t>(end - text_.c_str());
            return v;
        }
        std::string name;
        while (at_ < text_.size() && std::isalnum(static_cast<unsigned char>(text_[at_]))) name += text_[at_++];
        if (name == "pi") return std::numbers::pi;
        if (name.size() > 1 && name.size() < 6 && name[0] == 'k' && name.find_first_not_of("0123456789", 1) == std::string::npos) {
            const auto index = static_cast<std::size_t>(std::stoi(name.substr(1)));
            if (index >= values_.size()) fail();
            return values_[index];
        }
        if (!take("(")) fail();
        const double v = sum();
        if (!take(")")) fail();
        if (name == "sin") return std::sin(v);
        if (name == "cos") return std::cos(v);
        if (name == "tan") return std::tan(v);
        if (name == "asin") return std::asin(v);
        if (name == "acos") return std::acos(v);
        if (name == "atan") return std::atan(v);
        if (name == "exp") return std::exp(v);
        if (name == "log") return std::log(v);
        if (name == "sqrt") return std::sqrt(v);
        if (name == "abs" || name == "Abs") return std::abs(v);
        fail();
    }

    const std::string& text_;
    const std::vector<double>& values_;
    std::size_t at_ = 0;
    int depth_ = 0;
};
}  // namespace

double evaluate(const std::string& formula, const std::vector<double>& values) {
    const double v = Reader(formula, values).all();
    if (!std::isfinite(v)) throw std::invalid_argument("The angle " + formula + " has no value here");
    return v;
}

void apply_knobs(Circuit& circuit) {
    std::vector<double> values;
    for (const auto& knob : circuit.knobs) values.push_back(knob.value);
    for (auto& op : circuit.ops) {
        double* angles[] = {&op.param1, &op.param2, &op.param3};
        for (int i = 0; i < 3; ++i)
            if (!op.formula[i].empty()) *angles[i] = evaluate(op.formula[i], values);
    }
}
}  // namespace qsim
