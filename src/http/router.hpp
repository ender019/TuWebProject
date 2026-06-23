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

        /**
         * @brief Функция-обработчик HTTP-контекста.
         */
        using Handler = std::function<void(Context&)>;
        /**
         * @brief Middleware, оборачивающий обработчик другим обработчиком.
         */
        using Middleware = std::function<Handler(Handler)>;

        /**
         * @brief Группа маршрутов с общим базовым путём и middleware.
         */
        class RouterGroup;

        /**
         * @brief Маршрутизатор HTTP-запросов.
         */
        class Router
        {
        private:
            /**
             * @brief Обработчик маршрута вместе с цепочкой middleware.
             */
            struct HandleBlock {
                Handler handler;
                std::vector<Middleware> middlewares;
            };

            /**
             * @brief Узел дерева маршрутов.
             */
            struct Node {
                std::unordered_map<Method, HandleBlock> handle;
                std::map<std::string, Node, std::less<>> bor;

                std::optional<std::string> param;
            };

            Node _root;

            friend class RouterGroup;

        public:
            /**
             * @brief Создать пустой маршрутизатор.
             */
            Router();

            /**
             * @brief Зарегистрировать обработчик для HTTP-метода и пути.
             * @param method HTTP-метод маршрута.
             * @param path Путь маршрута. Path-параметры задаются как {name}.
             * @param func Функция-обработчик.
             * @throws std::invalid_argument Если обработчик пустой.
             * @throws std::runtime_error Если параметры маршрута конфликтуют.
             */
            void add_handler(Method method, std::string_view path, Handler func);
            /**
             * @brief Создать группу маршрутов от базового пути.
             * @param base_path Базовый путь группы.
             * @return Группа маршрутов.
             * @throws std::runtime_error Если параметры базового пути конфликтуют.
             */
            RouterGroup group(std::string base_path = "");
            /**
             * @brief Обработать HTTP-контекст через зарегистрированный маршрут.
             * @param context Контекст запроса/ответа.
             */
            void handle(Context& context) const;

            /**
             * @brief Уничтожить маршрутизатор.
             */
            ~Router() = default;
        };


        /**
         * @brief Группа маршрутов, привязанная к узлу маршрутизатора.
         */
        class RouterGroup
        {
        private:
            Router::Node *_root;
            std::vector<Middleware> _middlewares;
            std::unordered_set<std::string> _base_params;

            /**
             * @brief Создать группу от существующего узла маршрутизатора.
             * @param root Узел, от которого начинается группа.
             * @param base_params Уже занятые имена path-параметров.
             */
            RouterGroup(Router::Node* root, std::unordered_set<std::string> base_params);
            /**
             * @brief Создать группу от существующего узла с унаследованными middleware.
             * @param root Узел, от которого начинается группа.
             * @param base_params Уже занятые имена path-параметров.
             * @param _middlewares Middleware, применяемые к маршрутам группы.
             */
            RouterGroup(Router::Node* root, std::unordered_set<std::string> base_params, std::vector<Middleware> _middlewares);
            friend class Router;

        public:
            /**
             * @brief Создать пустую группу без привязки к маршрутизатору.
             */
            RouterGroup();

            /**
             * @brief Зарегистрировать обработчик для HTTP-метода и пути.
             * @param method HTTP-метод маршрута.
             * @param path Путь относительно группы.
             * @param func Функция-обработчик.
             * @throws std::runtime_error Если группа не привязана или параметры конфликтуют.
             * @throws std::invalid_argument Если обработчик пустой.
             */
            void add_handler(Method method, std::string_view path, Handler func);
            /**
             * @brief Добавить middleware ко всем последующим маршрутам группы.
             * @param mv Middleware-функция.
             */
            void add_middleware(Middleware mv);
            /**
             * @brief Создать вложенную группу маршрутов.
             * @param base_path Базовый путь вложенной группы.
             * @return Вложенная группа с унаследованными middleware.
             */
            RouterGroup group(std::string base_path = "");

            /**
             * @brief Уничтожить группу маршрутов.
             */
            ~RouterGroup() = default;
        };

    }
}
