#include <format>
#include <iostream>

#include "Common.hpp"
#include "NiriIPC.hpp"
#include "State.hpp"
#include "UI.hpp"
#include "waybar_cffi_module.h"

class Minimap {
   public:
    Minimap(GtkContainer* root_container, const wbcffi_config_entry* config_entries,
            size_t config_entries_len) {
        std::string output;
        std::string icon_theme;
        bool prefer_symbolic;
        std::vector<IconRewriteRule> icon_rewrite_rules;
        try {
            // Extract "output"
            output = ExtractFromConfig("output", config_entries, config_entries_len).asString();

            // Extract "icon-theme"
            icon_theme =
                ExtractFromConfig("icon-theme", config_entries, config_entries_len).asString();

            // Extract "prefer-symbolic"
            prefer_symbolic =
                ExtractFromConfig("prefer-symbolic", config_entries, config_entries_len).asBool();

            // Extract "rewrite"
            Json::Value overrides =
                ExtractFromConfig("rewrite", config_entries, config_entries_len);
            for (const auto& j : overrides) {
                IconRewriteRule rule;

                if (j.isMember("appid") && !j["appid"].asString().empty())
                    rule.appid = std::regex(j["appid"].asString());

                if (j.isMember("title") && !j["title"].asString().empty())
                    rule.title = std::regex(j["title"].asString());

                if (j.isMember("replace")) rule.replace = j["replace"].asString();

                if ((!rule.appid && !rule.title) || rule.replace.empty()) {
                    std::cerr << std::format(
                        "[MINIMAP] Config warning: malformed rewrite rule ignored {}",
                        j.toStyledString());
                    continue;
                }

                icon_rewrite_rules.push_back(std::move(rule));
            }

        } catch (const std::exception& e) {
            std::cerr << "[MINIMAP] Config error : " << e.what() << std::endl;
        }

        niriIPC = new NiriIPC;
        ui = new UI(root_container, *niriIPC, icon_theme, prefer_symbolic, icon_rewrite_rules);
        stateManager = new StateManager(output);

        niriIPC->subscribe([this](const std::string& event) {
            auto res = stateManager->handle_event(event);
            switch (res) {
                case StateChangeResult::VisualChange:
                    redraw_ui();
                    break;
                case StateChangeResult::Desync:
                    reconnect();
                    break;
                case StateChangeResult::NoChange:
                    break;
            }
        });

        niriIPC->connect_and_listen();
    }

    ~Minimap() {
        free(stateManager);
        free(ui);
        free(niriIPC);
    }

   private:
    NiriIPC* niriIPC;
    UI* ui;
    StateManager* stateManager;

    void reconnect() {
        std::cout << "[MINIMAP] reconnecting to niri event stream" << std::endl;
        niriIPC->disconnect();
        stateManager->clear();
        niriIPC->connect_and_listen();
    }

    void redraw_ui() {
        // std::cout << "[MINIMAP] rebuilding UI\n" << std::endl;
        // std::cout << *stateManager << std::endl;
        auto windows = stateManager->get_windows();
        ui->redraw(windows);
    }
};

extern "C" {

const size_t wbcffi_version = 2;

void* wbcffi_init(const wbcffi_init_info* init_info, const wbcffi_config_entry* config_entries,
                  size_t config_entries_len) {
    GtkContainer* root_container = init_info->get_root_widget(init_info->obj);
    Minimap* minimap = new Minimap(root_container, config_entries, config_entries_len);
    return minimap;
}

void wbcffi_deinit(void* ptr) {
    Minimap* minimap = static_cast<Minimap*>(ptr);
    delete minimap;
}
}