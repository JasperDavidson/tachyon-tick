#include "concepts.hpp"
#include "oracle_book.hpp"

class FeatureHandler {
  public:
    template <Feature F, typename... Ss, typename... Args> F &make_impl(type_list<Ss...>, Args &&...args) {
        return emplace<F>(std::get<Ss>(sources_)..., std::forward<Args>(args)...);
    }

    template <Feature F, typename... Args> F &make(Args &&...args) {
        return make_impl<F>(typename F::sources{}, std::forward<Args>(args)...);
    }

  private:
    std::tuple<OracleBook> sources_;
};
