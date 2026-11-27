// main.cpp - Starts the local web server that connects the frontend to the C++ Bank.
//
//   Browser (frontend)  --HTTP/JSON-->  main.cpp (routes)  -->  Bank  -->  FileManager  -->  CSV
//
// Routes so far:
//   GET  /api/health              -> proves the backend is running
//   GET  /api/stats               -> account and transaction counts
//   POST /api/accounts            -> create an account   (form fields: name, phone, email, openingBalance)
//   GET  /api/accounts?q=text     -> list / search accounts
//   GET  /api/accounts/SB1001     -> view one account
//   PUT  /api/accounts/SB1001     -> update name, phone, email
//   GET  /                        -> serves the files in the frontend/ folder

#include <iostream>
#include <sstream>
#include <stdexcept>

#include "Bank.h"
#include "httplib.h"   // single-file HTTP server library (MIT licence)

// ---------------------------------------------------------------------
//  Helpers that build JSON responses
// ---------------------------------------------------------------------

static std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

static void sendJson(httplib::Response& res, int status, const std::string& body) {
    res.status = status;
    res.set_content(body, "application/json");
}

static void sendError(httplib::Response& res, int status, const std::string& message) {
    sendJson(res, status, "{\"success\":false,\"error\":\"" + jsonEscape(message) + "\"}");
}

// Runs one request handler and converts any exception into a proper JSON error.
// This keeps the route code below short and free of repeated try/catch blocks.
template <typename Action>
static void handle(httplib::Response& res, Action action) {
    try {
        action();
    } catch (const std::invalid_argument& e) {   // bad user input
        sendError(res, 400, e.what());
    } catch (const std::out_of_range& e) {       // account not found
        sendError(res, 404, e.what());
    } catch (const std::exception& e) {          // anything else
        std::cerr << "[error] " << e.what() << "\n";
        sendError(res, 500, e.what());
    }
}

static std::string accountsToJson(const std::vector<Account>& list) {
    std::string json = "[";
    for (size_t i = 0; i < list.size(); i++) {
        if (i > 0) json += ",";
        json += list[i].toJSON();
    }
    return json + "]";
}

static std::string transactionsToJson(const std::vector<Transaction>& list) {
    std::string json = "[";
    for (size_t i = 0; i < list.size(); i++) {
        if (i > 0) json += ",";
        json += list[i].toJSON();
    }
    return json + "]";
}

// ---------------------------------------------------------------------
//  main
// ---------------------------------------------------------------------

int main() {
    const int PORT = 8080;

    // Paths are relative to the folder you run the program from (SmartBank/).
    Bank bank("data");
    try {
        bank.load();
    } catch (const std::exception& e) {
        std::cerr << "Startup error: " << e.what() << "\n";
        return 1;
    }

    httplib::Server server;
    server.set_payload_max_length(10 * 1024);   // requests here are tiny; reject huge ones

    // CORS: allows the same dashboard to be opened from a Vite/VS Code preview
    // server on another port while the C++ API still runs on port 8080.
    server.set_default_headers({
        {"Access-Control-Allow-Origin", "*"},
        {"Access-Control-Allow-Methods", "GET, POST, PUT, OPTIONS"},
        {"Access-Control-Allow-Headers", "Content-Type"}
    });
    server.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        res.status = 204;
    });

    // Serve index.html, style.css, script.js
    if (!server.set_mount_point("/", "frontend")) {
        std::cerr << "Warning: 'frontend' folder not found. Run from the SmartBank folder.\n";
    }

    // ---- Phase 1 routes ----
    server.Get("/api/health", [](const httplib::Request&, httplib::Response& res) {
        sendJson(res, 200, "{\"status\":\"ok\",\"message\":\"C++ backend is running\"}");
    });

    server.Get("/api/stats", [&bank](const httplib::Request&, httplib::Response& res) {
        std::ostringstream json;
        json << "{\"accounts\":" << bank.getAccountCount()
             << ",\"transactions\":" << bank.getTransactionCount() << "}";
        sendJson(res, 200, json.str());
    });

    // ---- Phase 2 routes: accounts ----

    // Create account
    server.Post("/api/accounts", [&bank](const httplib::Request& req, httplib::Response& res) {
        handle(res, [&]() {
            Account account = bank.createAccount(req.get_param_value("name"),
                                                 req.get_param_value("phone"),
                                                 req.get_param_value("email"),
                                                 req.get_param_value("openingBalance"));
            sendJson(res, 201, "{\"success\":true,\"account\":" + account.toJSON() + "}");
        });
    });

    // List or search accounts: /api/accounts?q=rahul
    server.Get("/api/accounts", [&bank](const httplib::Request& req, httplib::Response& res) {
        handle(res, [&]() {
            std::vector<Account> list = bank.searchAccounts(req.get_param_value("q"));
            sendJson(res, 200, "{\"success\":true,\"accounts\":" + accountsToJson(list) + "}");
        });
    });

    // View one account: /api/accounts/SB1001
    server.Get(R"(/api/accounts/(\w+))", [&bank](const httplib::Request& req, httplib::Response& res) {
        handle(res, [&]() {
            Account account = bank.getAccount(req.matches[1]);
            sendJson(res, 200, "{\"success\":true,\"account\":" + account.toJSON() + "}");
        });
    });

    // Update account details
    server.Put(R"(/api/accounts/(\w+))", [&bank](const httplib::Request& req, httplib::Response& res) {
        handle(res, [&]() {
            Account account = bank.updateAccount(req.matches[1],
                                                 req.get_param_value("name"),
                                                 req.get_param_value("phone"),
                                                 req.get_param_value("email"));
            sendJson(res, 200, "{\"success\":true,\"account\":" + account.toJSON() + "}");
        });
    });

    // ---- Phase 3 routes: deposit and withdrawal ----

    server.Post("/api/deposit", [&bank](const httplib::Request& req, httplib::Response& res) {
        handle(res, [&]() {
            Transaction t = bank.deposit(req.get_param_value("accountNumber"),
                                         req.get_param_value("amount"));
            Account updated = bank.getAccount(t.getAccountNumber());
            sendJson(res, 200, "{\"success\":true,\"transaction\":" + t.toJSON() +
                               ",\"account\":" + updated.toJSON() + "}");
        });
    });

    server.Post("/api/withdraw", [&bank](const httplib::Request& req, httplib::Response& res) {
        handle(res, [&]() {
            Transaction t = bank.withdraw(req.get_param_value("accountNumber"),
                                          req.get_param_value("amount"));
            Account updated = bank.getAccount(t.getAccountNumber());
            sendJson(res, 200, "{\"success\":true,\"transaction\":" + t.toJSON() +
                               ",\"account\":" + updated.toJSON() + "}");
        });
    });

    // ---- Phase 4 route: transfer ----

    server.Post("/api/transfer", [&bank](const httplib::Request& req, httplib::Response& res) {
        handle(res, [&]() {
            const std::string from = req.get_param_value("fromAccount");
            const std::string to = req.get_param_value("toAccount");
            bank.transfer(from, to, req.get_param_value("amount"));
            Account fromAccount = bank.getAccount(from);
            Account toAccount = bank.getAccount(to);
            sendJson(res, 200, "{\"success\":true,\"message\":\"Transfer completed.\","
                               "\"from\":" + fromAccount.toJSON() +
                               ",\"to\":" + toAccount.toJSON() + "}");
        });
    });

    // ---- Phase 5 route: transaction history ----

    // /api/transactions?account=SB1001&type=DEPOSIT&q=text
    server.Get("/api/transactions", [&bank](const httplib::Request& req, httplib::Response& res) {
        handle(res, [&]() {
            std::vector<Transaction> list = bank.getTransactions(
                req.get_param_value("account"),
                req.get_param_value("type"),
                req.get_param_value("q"));
            sendJson(res, 200, "{\"success\":true,\"transactions\":" +
                               transactionsToJson(list) + "}");
        });
    });

    // ---- Phase 6 route: smart analytics ----

    server.Get("/api/analytics", [&bank](const httplib::Request&, httplib::Response& res) {
        handle(res, [&]() {
            sendJson(res, 200, "{\"success\":true,\"analytics\":" + bank.getAnalyticsJSON() + "}");
        });
    });

    std::cout << "Smart Bank server running at http://localhost:" << PORT << "\n";
    std::cout << "Press Ctrl+C to stop.\n";

    if (!server.listen("127.0.0.1", PORT)) {   // 127.0.0.1 = this computer only
        std::cerr << "Could not start server. Is port " << PORT << " already in use?\n";
        return 1;
    }
    return 0;
}
