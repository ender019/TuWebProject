#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "http/http.hpp"

namespace TuWeb {
    namespace Http {

        using Handler = std::function<void(Context&)>;
        using Middleware = std::function<Handler(Handler)>;

        class RouterGroup;

        /**
         * @brief Маршрутизатор HTTP-запросов.
         */
        class Router
        {
        private:
            struct HandleBlock {
                Handler handler;
                std::vector<Middleware> middlewares;
            };

            struct Node {
                std::unordered_map<Method, HandleBlock> handle;
                std::map<std::string, Node, std::less<>> bor;

                std::optional<std::string> param;
            };

            Node _root;

            friend class RouterGroup;

        public:
            Router();

            /**
             * @brief Зарегистрировать обработчик для HTTP-метода и пути.
             */
            void add_handler(Method method, std::string_view path, Handler func);
            RouterGroup group(std::string base_path = "");
            /**
             * @brief Найти обработчик для HTTP-контекста и заполнить path-параметры.
             */
            void handle(Context& context) const;

            ~Router() = default;
        };


        class RouterGroup
        {
        private:
            Router::Node *_root;
            std::vector<Middleware> _middlewares;
            std::unordered_set<std::string> _base_params;

            RouterGroup(Router::Node* root, std::unordered_set<std::string> base_params);
            RouterGroup(Router::Node* root, std::unordered_set<std::string> base_params, std::vector<Middleware> _middlewares);
            friend class Router;

        public:
            RouterGroup();

            /**
             * @brief Зарегистрировать обработчик для HTTP-метода и пути.
             */
            void add_handler(Method method, std::string_view path, Handler func);
            void add_middleware(Middleware mv);
            RouterGroup group(std::string base_path = "");

            ~RouterGroup() = default;
        };

    }
}
