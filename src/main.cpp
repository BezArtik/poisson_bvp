#include <cstdlib>
#include <exception>
#include <exprtk.hpp>
#include <filesystem>
#include <format>
#include <iostream>
#include <print>
#include <string_view>
#include <toml++/toml.hpp>

namespace {

using scalar = double;

struct config {
  scalar a_;
  scalar b_;
  scalar c_;
  scalar d_;

  std::size_t n_;
  std::size_t m_;

  std::string exact_;
  std::string f_;

  scalar eps_;
  std::size_t max_iter_;

  std::filesystem::path output_dir_;
};

template <typename T>
T get_value(const toml::table& tbl, std::string_view path) {
  if (auto val = tbl.at_path(path).value<T>()) return *val;
  throw std::runtime_error(std::format("Missing or invalid config field: {}", path));
}

config load_config(std::string_view path) {
  auto tbl = toml::table{};
  try {
    tbl = toml::parse_file(path);
  } catch (const toml::parse_error& e) {
    throw std::runtime_error(std::format("TOML parse error: {}", e.description()));
  }

  auto cfg = config{};
  cfg.a_ = get_value<scalar>(tbl, "problem.a");
  cfg.b_ = get_value<scalar>(tbl, "problem.b");
  cfg.c_ = get_value<scalar>(tbl, "problem.c");
  cfg.d_ = get_value<scalar>(tbl, "problem.d");

  cfg.n_ = get_value<std::size_t>(tbl, "problem.n");
  cfg.m_ = get_value<std::size_t>(tbl, "problem.m");

  cfg.exact_ = get_value<std::string>(tbl, "problem.exact");
  cfg.f_ = get_value<std::string>(tbl, "problem.rhs.f");

  cfg.eps_ = get_value<scalar>(tbl, "solver.eps");
  cfg.max_iter_ = get_value<std::size_t>(tbl, "solver.max_iter");

  cfg.output_dir_ = get_value<std::string>(tbl, "output.dir");

  return cfg;
}

struct expr_2d {
  expr_2d(const std::string& src) {
    symtab_.add_variable("x", x_);
    symtab_.add_variable("y", y_);
    expr_.register_symbol_table(symtab_);
    exprtk::parser<scalar> parser;
    if (!parser.compile(src, expr_)) throw std::runtime_error{std::format("Failed to compile: {}", src)};
  }
  auto operator()(scalar x, scalar y) const {
    x_ = x;
    y_ = y;
    return expr_.value();
  }

  mutable scalar x_{}, y_{};
  exprtk::symbol_table<scalar> symtab_;
  exprtk::expression<scalar> expr_;
};

class field2d {
 public:
  field2d(scalar a, scalar b, scalar c, scalar d, std::size_t n, std::size_t m)
      : a_(a),
        c_(c),
        n_(n),
        m_(m),
        h_((b - a) / static_cast<scalar>(n)),
        k_((d - c) / static_cast<scalar>(m)),
        data_((n + 1) * (m + 1)) {}

  [[nodiscard]] scalar x(std::size_t i) const noexcept { return a_ + static_cast<scalar>(i) * h_; }
  [[nodiscard]] scalar y(std::size_t j) const noexcept { return c_ + static_cast<scalar>(j) * k_; }
  [[nodiscard]] std::size_t n() const noexcept { return n_; }
  [[nodiscard]] std::size_t m() const noexcept { return m_; }
  [[nodiscard]] scalar h() const noexcept { return h_; }
  [[nodiscard]] scalar k() const noexcept { return k_; }

  [[nodiscard]] scalar& operator[](std::size_t i, std::size_t j) noexcept { return data_[i * (m_ + 1) + j]; }
  [[nodiscard]] const scalar& operator[](std::size_t i, std::size_t j) const noexcept {
    return data_[i * (m_ + 1) + j];
  }

 private:
  scalar a_, c_;
  std::size_t n_, m_;
  scalar h_, k_;
  std::vector<scalar> data_;
};

template <typename ExactFunc>
  requires std::invocable<ExactFunc, scalar, scalar>
void save_matrix_csv(const field2d& v, const ExactFunc& exact, const std::filesystem::path& path) {
  auto file = std::ofstream{path};
  if (!file) throw std::runtime_error(std::format("Cannot open {}", path.string()));

  std::println(file, "i,j,x,y,v,u,error");

  for (std::size_t i = 0; i <= v.n(); ++i) {
    for (std::size_t j = 0; j <= v.m(); ++j) {
      const auto x = v.x(i);
      const auto y = v.y(j);
      const auto val = v[i, j];
      const auto u = exact(x, y);
      std::println(file, "{},{},{},{},{},{},{}", i, j, x, y, val, u, val - u);
    }
  }
}

template <typename F>
concept scalar_function_2d =
    std::invocable<F, scalar, scalar> && std::convertible_to<std::invoke_result_t<F, scalar, scalar>, scalar>;

template <scalar_function_2d F>
class poisson_solver {
 public:
  poisson_solver(field2d& v, F f) : v_(v), f_(std::move(f)) {}

  [[nodiscard]] scalar iterate() {
    const auto h2 = v_.h() * v_.h();
    const auto k2 = v_.k() * v_.k();
    const auto denom = 2.0 * (1.0 / h2 + 1.0 / k2);

    auto max_diff = scalar{};
    for (std::size_t i = 1; i < v_.n(); ++i) {
      for (std::size_t j = 1; j < v_.m(); ++j) {
        const auto old_val = v_[i, j];
        const auto stencil =
            (v_[i + 1, j] + v_[i - 1, j]) / h2 + (v_[i, j + 1] + v_[i, j - 1]) / k2 + std::invoke(f_, v_.x(i), v_.y(j));
        v_[i, j] = stencil / denom;
        max_diff = std::max(max_diff, std::abs(v_[i, j] - old_val));
      }
    }
    return max_diff;
  }

 private:
  field2d& v_;
  F f_;
};

template <scalar_function_2d F>
[[nodiscard]] scalar compute_residual(const field2d& v, const F& f) {
  const auto h2 = v.h() * v.h();
  const auto k2 = v.k() * v.k();

  auto sum_sq = scalar{};
  for (std::size_t i = 1; i < v.n(); ++i) {
    for (std::size_t j = 1; j < v.m(); ++j) {
      const auto r = (v[i + 1, j] - 2.0 * v[i, j] + v[i - 1, j]) / h2 +
                     (v[i, j + 1] - 2.0 * v[i, j] + v[i, j - 1]) / k2 + std::invoke(f, v.x(i), v.y(j));
      sum_sq += r * r;
    }
  }
  return std::sqrt(sum_sq);
}

template <scalar_function_2d ExactFunc>
[[nodiscard]] scalar compute_error(const field2d& v, const ExactFunc& exact) {
  auto z_inf = scalar{};
  for (std::size_t i = 1; i < v.n(); ++i) {
    for (std::size_t j = 1; j < v.m(); ++j) {
      z_inf = std::max(z_inf, std::abs(v[i, j] - std::invoke(exact, v.x(i), v.y(j))));
    }
  }
  return z_inf;
}

void run(const config& cfg) {
  if (!cfg.output_dir_.empty()) std::filesystem::create_directories(cfg.output_dir_);

  auto v = field2d{cfg.a_, cfg.b_, cfg.c_, cfg.d_, cfg.n_, cfg.m_};

  auto f = expr_2d{cfg.f_};
  auto u_exact = expr_2d{cfg.exact_};

  for (std::size_t i = 0; i <= cfg.n_; ++i) {
    v[i, 0] = u_exact(v.x(i), v.y(0));
    v[i, cfg.m_] = u_exact(v.x(i), v.y(cfg.m_));
  }
  for (std::size_t j = 0; j <= cfg.m_; ++j) {
    v[0, j] = u_exact(v.x(0), v.y(j));
    v[cfg.n_, j] = u_exact(v.x(cfg.n_), v.y(j));
  }

  auto solver = poisson_solver{v, [&f](auto x, auto y) { return f(x, y); }};

  auto iter = std::size_t{};
  auto eps_n = scalar{};

  while (true) {
    ++iter;
    eps_n = solver.iterate();

    if (iter == 1 || iter == 2) save_matrix_csv(v, u_exact, cfg.output_dir_ / std::format("iter_{}.csv", iter));

    if (eps_n <= cfg.eps_ || iter >= cfg.max_iter_) break;
  }

  save_matrix_csv(v, u_exact, cfg.output_dir_ / "final.csv");

  const auto res_norm = compute_residual(v, f);
  const auto z_inf = compute_error(v, u_exact);

  std::println(std::cerr, "iterations = {}", iter);
  std::println(std::cerr, "eps_N = ||V^N - V^(N-1)||_inf = {}", eps_n);
  std::println(std::cerr, "||R^N||_2 = {}", res_norm);
  std::println(std::cerr, "||Z^N||_inf = {}", z_inf);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    std::println(std::cerr, "Usage: {} <config.toml>", argv[0]);
    return EXIT_FAILURE;
  }
  try {
    const auto cfg = load_config(argv[1]);
    run(cfg);
    return EXIT_SUCCESS;
  } catch (const std::exception& e) {
    std::println(std::cerr, "Error: {}", e.what());
    return EXIT_FAILURE;
  }
}
