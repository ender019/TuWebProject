#include "http/router.hpp"

#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <unordered_map>
#include <utility>
#include <vector>

namespace TuWeb {
    namespace Http {
        namespace {
            using PathParams = std::unordered_map<std::string, std::string>;

            std::vector<std::string_view> split_path(std::string_view path) {
                std::vector<std::string_view> segments;
                std::size_t begin = 0;

                while (begin < path.size()) {
                    while (begin < path.size() && path[begin] == '/') {
                        ++begin;
                    }

                    const std::size_t end = path.find('/', begin);
                    const std::size_t segment_end =
                        end == std::string_view::npos ? path.size() : end;

                    if (segment_end > begin) {
                        segments.emplace_back(path.substr(begin, segment_end - begin));
                    }

                    if (end == std::string_view::npos) {
                        break;
                    }
                    begin = end + 1;
                }

                return segments;
            }

            bool is_param_segment(std::string_view segment) {
                return (segment.size() > 2 && segment.front() == '{' && segment.back() == '}');
            }

            bool contains_param(const std::unordered_set<std::string>& params,
                                std::string_view name) {
                return params.count(std::string(name)) == 1;
            }

            std::string param_key(std::string_view name) {
                std::string key;
                key.reserve(name.size() + 2);
                key += '{';
                key += name;
                key += '}';
                return key;
            }

            void set_error_response(Context& context, StatusCode status, std::string body) {
                context.set_status(status);
                context.set_header("Content-Type", "application/json");
                context.set_body(std::move(body));
            }

        }

        ////////////////////////////////////////////////////////////////////
        // -------------------------- Router ----------------------------- //
        ////////////////////////////////////////////////////////////////////

        Router::Router() = default;

        void Router::add_handler(Method method, std::string_view path, Handler func) {
            if (func == nullptr) {
                throw std::invalid_argument("router handler must not be null");
            }

            std::unordered_set<std::string> params;
            Node* node = &_root;

            for (std::string_view segment : split_path(path)) {
                std::string key(segment);

                if (is_param_segment(segment)) {
                    const std::string_view name = segment.substr(1, segment.size() - 2);
                    if (contains_param(params, name)) {
                        throw std::runtime_error("duplicate route parameter name");
                    }
                    if (node->param && node->param.value() != name) {
                        throw std::runtime_error("conflicting route parameter name");
                    } else if (!node->param) {
                        node->param = std::string(name);
                    }
                    params.emplace(*node->param);
                    key = param_key(*node->param);
                }

                auto it = node->bor.try_emplace(std::move(key)).first;
                node = &it->second;
            }

            node->handle[method] = HandleBlock{func, {}};
        }

        RouterGroup Router::group(std::string base_path) {
            std::unordered_set<std::string> params;
            Node* node = &_root;

            for (std::string_view segment : split_path(base_path)) {
                std::string key(segment);

                if (is_param_segment(segment)) {
                    const std::string_view name = segment.substr(1, segment.size() - 2);
                    if (contains_param(params, name)) {
                        throw std::runtime_error("duplicate route parameter name");
                    }
                    if (node->param && node->param.value() != name) {
                        throw std::runtime_error("conflicting route parameter name");
                    } else if (!node->param) {
                        node->param = std::string(name);
                    }
                    params.emplace(*node->param);
                    key = param_key(*node->param);
                }

                auto it = node->bor.try_emplace(std::move(key)).first;
                node = &it->second;
            }

            return RouterGroup(node, std::move(params));
        }

        void Router::handle(Context& context) const {
            const Node* node = &_root;
            PathParams params;

            for (std::string_view segment : split_path(context.get_path())) {
                const auto exact = node->bor.find(segment);
                if (exact != node->bor.end()) {
                    node = &exact->second;
                    continue;
                }

                if (!node->param) {
                    set_error_response(context, StatusCode::NotFound, "Path not found");
                    return;
                }

                params[*node->param] = std::string(segment);
                const auto param = node->bor.find(param_key(*node->param));
                if (param == node->bor.end()) {
                    set_error_response(context, StatusCode::NotFound, "Path not found");
                    return;
                }
                node = &param->second;
            }

            const auto handler = node->handle.find(context.get_method());
            if (handler == node->handle.end()) {
                set_error_response(context, StatusCode::MethodNotAllowed, "Method not allowed");
                return;
            }

            for (const auto& param : params) {
                context.set_param(param.first, param.second);
            }

            try {
                auto func = handler->second.handler;
                for (auto mv : handler->second.middlewares) {
                    func = mv(func);
                }
                func(context);
            } catch (const std::exception& e) {
                set_error_response(
                    context,
                    StatusCode::InternalServerError,
                    std::string("Handler error: ") + e.what()
                );
            } catch (...) {
                set_error_response(
                    context,
                    StatusCode::InternalServerError,
                    "Unknown handler error"
                );
            }
        }

        ////////////////////////////////////////////////////////////////////
        // ----------------------- RouterGroup --------------------------- //
        ////////////////////////////////////////////////////////////////////

        RouterGroup::RouterGroup(Router::Node* root, std::unordered_set<std::string> base_params)
            : _root(root), _base_params(std::move(base_params)) {}

        RouterGroup::RouterGroup(Router::Node* root, std::unordered_set<std::string> base_params, std::vector<Middleware> middlewares)
            : _root(root), _middlewares(middlewares), _base_params(std::move(base_params)) {}

        RouterGroup::RouterGroup() : _root(nullptr) {}

        void RouterGroup::add_handler(Method method, std::string_view path, Handler func) {
            if (_root == nullptr) {
                throw std::runtime_error("router group is not bound to a router");
            }
            if (func == nullptr) {
                throw std::invalid_argument("router handler must not be null");
            }

            std::unordered_set<std::string> params = _base_params;
            Router::Node* node = _root;

            for (std::string_view segment : split_path(path)) {
                std::string key(segment);

                if (is_param_segment(segment)) {
                    const std::string_view name = segment.substr(1, segment.size() - 2);
                    if (contains_param(params, name)) {
                        throw std::runtime_error("duplicate route parameter name");
                    }
                    if (node->param && node->param.value() != name) {
                        throw std::runtime_error("conflicting route parameter name");
                    } else if (!node->param) {
                        node->param = std::string(name);
                    }
                    params.emplace(*node->param);
                    key = param_key(*node->param);
                }

                auto it = node->bor.try_emplace(std::move(key)).first;
                node = &it->second;
            }

            node->handle[method] = Router::HandleBlock{ func, _middlewares };
        }

        void RouterGroup::add_middleware(Middleware mv) {
            _middlewares.push_back(mv);
        }

        RouterGroup RouterGroup::group(std::string base_path) {
            std::unordered_set<std::string> params(_base_params);
            Router::Node* node = _root;

            for (std::string_view segment : split_path(base_path)) {
                std::string key(segment);

                if (is_param_segment(segment)) {
                    const std::string_view name = segment.substr(1, segment.size() - 2);
                    if (contains_param(params, name)) {
                        throw std::runtime_error("duplicate route parameter name");
                    }
                    if (node->param && node->param.value() != name) {
                        throw std::runtime_error("conflicting route parameter name");
                    } else if (!node->param) {
                        node->param = std::string(name);
                    }
                    params.emplace(*node->param);
                    key = param_key(*node->param);
                }

                auto it = node->bor.try_emplace(std::move(key)).first;
                node = &it->second;
            }

            return RouterGroup(node, std::move(params), _middlewares);
        }
    }
}
