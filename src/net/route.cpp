#include "../../include/net/route.hpp"
#include "../../include/net/router.hpp"

#include <regex>
#include <utility>

using std::regex_match;
using std::smatch;

Route::Route(
          string  method,
    const string& path,
    route_handler handler
) : 
    method_(std::move(method)),
    handler_(std::move(handler))
{
    this->path_pattern_ = regex(
        Router::path_to_regex(
            path, 
            this->param_names_
        )
    );
}

bool Route::match(
    const string& method,
    const string& path,
    route_parameters& params
) const {
    if (this->method_ != method) return false;

    smatch matches;
    if (
        !regex_match(
            path,
            matches,
            this->path_pattern_
        )
    ) return false;

    for (size_t i = 0; i < this->param_names_.size(); i++) {
        params[this->param_names_[i]] = matches[i + 1].str();
    }

    return true;
}

bool Route::path_matches(
    const string& path,
    route_parameters& params
) const {
    smatch matches;
    if (
        !regex_match(
            path,
            matches,
            this->path_pattern_
        )
    ) return false;

    for (size_t i = 0; i < this->param_names_.size(); i++) {
        params[this->param_names_[i]] = matches[i + 1].str();
    }

    return true;
}