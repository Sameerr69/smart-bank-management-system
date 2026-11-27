// Bank.cpp - Implementation of the Bank class.
#include "Bank.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <utility>

// ======================================================================
//  Small helper functions (only visible inside this file)
// ======================================================================

static const double MAX_AMOUNT = 10000000.0;   // 1 crore - sanity limit

static std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) start++;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) end--;
    return s.substr(start, end - start);
}

static std::string toLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static std::tm currentTm() {
    std::time_t now = std::time(nullptr);
    std::tm result{};
    std::tm* converted = std::localtime(&now);   // portable on MSVC, MinGW and Linux
    if (converted != nullptr) result = *converted;
    return result;
}

static std::string currentDate() {            // YYYY-MM-DD
    std::tm t = currentTm();
    std::ostringstream out;
    out << std::put_time(&t, "%Y-%m-%d");
    return out.str();
}

static std::string currentTime() {            // HH:MM:SS
    std::tm t = currentTm();
    std::ostringstream out;
    out << std::put_time(&t, "%H:%M:%S");
    return out.str();
}

// Returns the first day of the month "monthsBack" months before now.
static std::tm monthStart(int monthsBack) {
    std::tm t = currentTm();
    t.tm_mday = 1;
    t.tm_hour = 12;
    t.tm_min = 0;
    t.tm_sec = 0;
    t.tm_isdst = -1;
    t.tm_mon -= monthsBack;          // mktime normalises values outside 0..11
    std::time_t timeValue = std::mktime(&t);
    std::tm out{};
    std::tm* converted = std::localtime(&timeValue);
    if (converted != nullptr) out = *converted;
    return out;
}

static std::string formatMoney(double value) {   // 1234.5 -> "1234.50"
    std::ostringstream out;
    out << std::fixed << std::setprecision(2) << value;
    return out.str();
}

static std::string jsonEscapeText(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

// ---------------- input validation ----------------
// Each function trims the text, checks it, and returns the clean value
// or throws std::invalid_argument with a message the user can read.

static std::string validateName(const std::string& raw) {
    std::string name = trim(raw);
    if (name.size() < 2 || name.size() > 50)
        throw std::invalid_argument("Name must be 2 to 50 characters long.");
    int letters = 0;
    for (char ch : name) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (std::isalpha(c)) letters++;
        else if (c != ' ' && c != '.' && c != '\'' && c != '-')
            throw std::invalid_argument("Name can contain only letters, spaces, . ' and -");
    }
    if (letters < 2) throw std::invalid_argument("Name must contain at least 2 letters.");
    return name;
}

static std::string validatePhone(const std::string& raw) {
    std::string phone = trim(raw);
    if (phone.size() != 10)
        throw std::invalid_argument("Phone number must be exactly 10 digits.");
    for (char ch : phone) {
        if (!std::isdigit(static_cast<unsigned char>(ch)))
            throw std::invalid_argument("Phone number must contain digits only.");
    }
    if (phone[0] < '6')
        throw std::invalid_argument("Phone number must start with 6, 7, 8 or 9.");
    return phone;
}

static std::string validateEmail(const std::string& raw) {
    std::string email = trim(raw);
    if (email.empty() || email.size() > 60)
        throw std::invalid_argument("Email must be 1 to 60 characters long.");

    size_t at = email.find('@');
    if (at == std::string::npos || at != email.rfind('@') || at == 0)
        throw std::invalid_argument("Email must look like name@example.com");

    for (char ch : email) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (!std::isalnum(c) && std::string("@._%+-").find(ch) == std::string::npos)
            throw std::invalid_argument("Email contains an invalid character.");
    }

    std::string domain = email.substr(at + 1);
    size_t dot = domain.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 >= domain.size())
        throw std::invalid_argument("Email must look like name@example.com");
    return email;
}

// ======================================================================
//  Bank - basics
// ======================================================================

Bank::Bank(const std::string& dataFolder) : fileManager(dataFolder) {}

void Bank::load() {
    std::lock_guard<std::mutex> lock(mtx);
    fileManager.initialize();
    accounts = fileManager.loadAccounts();
    transactions = fileManager.loadTransactions();
}

size_t Bank::getAccountCount() const {
    std::lock_guard<std::mutex> lock(mtx);
    return accounts.size();
}

size_t Bank::getTransactionCount() const {
    std::lock_guard<std::mutex> lock(mtx);
    return transactions.size();
}

double Bank::parseAmount(const std::string& text) {
    std::string s = trim(text);
    if (s.empty()) throw std::invalid_argument("Amount is required.");

    double value = 0.0;
    size_t used = 0;
    try {
        value = std::stod(s, &used);
    } catch (const std::exception&) {
        throw std::invalid_argument("Amount must be a number.");
    }
    if (used != s.size()) throw std::invalid_argument("Amount must be a number.");
    if (!std::isfinite(value)) throw std::invalid_argument("Amount must be a number.");
    if (value < 0) throw std::invalid_argument("Amount cannot be negative.");
    if (value > MAX_AMOUNT) throw std::invalid_argument("Amount is too large (maximum 1,00,00,000).");

    // allow at most 2 decimal places (paise)
    double cents = value * 100.0;
    if (std::fabs(cents - std::round(cents)) > 1e-6)
        throw std::invalid_argument("Amount can have at most 2 decimal places.");
    return std::round(cents) / 100.0;
}

// ======================================================================
//  Private helpers
// ======================================================================

std::string Bank::generateAccountNumber() const {
    // Look at every existing number "SB1001", "SB1002"... and use highest + 1.
    int highest = 1000;   // so the first account becomes SB1001
    for (const Account& a : accounts) {
        std::string no = a.getAccountNumber();
        if (no.size() > 2 && no.compare(0, 2, "SB") == 0) {
            try {
                highest = std::max(highest, std::stoi(no.substr(2)));
            } catch (const std::exception&) { /* ignore malformed numbers */ }
        }
    }
    return "SB" + std::to_string(highest + 1);
}

// offset lets a transfer reserve two IDs at once (the outgoing and incoming rows).
std::string Bank::generateTransactionId(int offset) const {
    int highest = 0;
    for (const Transaction& t : transactions) {
        std::string id = t.getId();
        if (id.size() > 1 && id[0] == 'T') {
            try {
                highest = std::max(highest, std::stoi(id.substr(1)));
            } catch (const std::exception&) { }
        }
    }
    std::ostringstream out;
    out << 'T' << std::setw(5) << std::setfill('0') << (highest + 1 + offset);
    return out.str();
}

Account* Bank::findByNumber(const std::string& accountNumber) {
    for (Account& a : accounts) {
        if (a.getAccountNumber() == accountNumber) return &a;
    }
    return nullptr;
}

const Account* Bank::findByNumber(const std::string& accountNumber) const {
    for (const Account& a : accounts) {
        if (a.getAccountNumber() == accountNumber) return &a;
    }
    return nullptr;
}

void Bank::checkPhoneNotUsed(const std::string& phone, const std::string& ignoreAccount) const {
    for (const Account& a : accounts) {
        if (a.getPhone() == phone && a.getAccountNumber() != ignoreAccount) {
            throw std::invalid_argument("This phone number is already registered to account " +
                                        a.getAccountNumber() + ".");
        }
    }
}

// ======================================================================
//  Phase 2 - account management
// ======================================================================

Account Bank::createAccount(const std::string& rawName, const std::string& rawPhone,
                            const std::string& rawEmail, const std::string& openingBalanceText) {
    // 1. Validate everything BEFORE touching any data.
    std::string name = validateName(rawName);
    std::string phone = validatePhone(rawPhone);
    std::string email = validateEmail(rawEmail);
    double openingBalance = parseAmount(openingBalanceText.empty() ? "0" : openingBalanceText);

    std::lock_guard<std::mutex> lock(mtx);
    checkPhoneNotUsed(phone, "");

    // 2. Build the new account in memory.
    Account account(generateAccountNumber(), name, phone, email, openingBalance, currentDate());
    accounts.push_back(account);

    // 3. Save to CSV. If saving fails, undo the in-memory change.
    try {
        fileManager.saveAccounts(accounts);
        if (openingBalance > 0) {
            // The opening balance is recorded as a deposit so the history always adds up.
            Transaction t(generateTransactionId(), "DEPOSIT", account.getAccountNumber(), "-",
                          openingBalance, openingBalance, currentDate(), currentTime());
            fileManager.appendTransaction(t);
            transactions.push_back(t);
        }
    } catch (const std::exception&) {
        accounts.pop_back();
        try { fileManager.saveAccounts(accounts); } catch (const std::exception&) { }
        throw std::runtime_error("Could not save the new account to file.");
    }
    return account;
}

Account Bank::getAccount(const std::string& accountNumber) const {
    std::lock_guard<std::mutex> lock(mtx);
    const Account* found = findByNumber(accountNumber);
    if (found == nullptr) throw std::out_of_range("Account " + accountNumber + " was not found.");
    return *found;   // returns a copy, so it is safe to use after the lock is released
}

std::vector<Account> Bank::searchAccounts(const std::string& rawQuery) const {
    std::string query = toLower(trim(rawQuery));

    std::lock_guard<std::mutex> lock(mtx);
    std::vector<Account> results;
    for (const Account& a : accounts) {
        if (query.empty() ||
            toLower(a.getAccountNumber()).find(query) != std::string::npos ||
            toLower(a.getName()).find(query) != std::string::npos ||
            a.getPhone().find(query) != std::string::npos ||
            toLower(a.getEmail()).find(query) != std::string::npos) {
            results.push_back(a);
        }
    }
    return results;
}

Account Bank::updateAccount(const std::string& accountNumber, const std::string& rawName,
                            const std::string& rawPhone, const std::string& rawEmail) {
    std::string name = validateName(rawName);
    std::string phone = validatePhone(rawPhone);
    std::string email = validateEmail(rawEmail);

    std::lock_guard<std::mutex> lock(mtx);
    Account* account = findByNumber(accountNumber);
    if (account == nullptr) throw std::out_of_range("Account " + accountNumber + " was not found.");
    checkPhoneNotUsed(phone, accountNumber);

    Account backup = *account;   // keep the old values in case saving fails
    account->setName(name);
    account->setPhone(phone);
    account->setEmail(email);

    try {
        fileManager.saveAccounts(accounts);
    } catch (const std::exception&) {
        *account = backup;
        throw std::runtime_error("Could not save the changes to file.");
    }
    return *account;
}

// ======================================================================
//  Phase 3 - deposit and withdrawal
// ======================================================================

Transaction Bank::deposit(const std::string& accountNumber, const std::string& amountText) {
    double amount = parseAmount(amountText);
    if (amount <= 0) throw std::invalid_argument("Amount must be greater than zero.");

    std::lock_guard<std::mutex> lock(mtx);
    Account* account = findByNumber(accountNumber);
    if (account == nullptr) throw std::out_of_range("Account " + accountNumber + " was not found.");

    double oldBalance = account->getBalance();
    account->setBalance(oldBalance + amount);

    Transaction t(generateTransactionId(), "DEPOSIT", accountNumber, "-", amount,
                  account->getBalance(), currentDate(), currentTime());

    try {
        fileManager.saveAccounts(accounts);
        fileManager.appendTransaction(t);
    } catch (const std::exception&) {
        account->setBalance(oldBalance);                 // undo the in-memory change
        try { fileManager.saveAccounts(accounts); } catch (const std::exception&) { }
        throw std::runtime_error("Could not save the deposit to file.");
    }

    transactions.push_back(t);
    return t;
}

Transaction Bank::withdraw(const std::string& accountNumber, const std::string& amountText) {
    double amount = parseAmount(amountText);
    if (amount <= 0) throw std::invalid_argument("Amount must be greater than zero.");

    std::lock_guard<std::mutex> lock(mtx);
    Account* account = findByNumber(accountNumber);
    if (account == nullptr) throw std::out_of_range("Account " + accountNumber + " was not found.");

    if (account->getBalance() < amount) {
        throw std::invalid_argument("Insufficient balance in " + accountNumber +
                                    ". Available balance: Rs. " + formatMoney(account->getBalance()));
    }

    double oldBalance = account->getBalance();
    account->setBalance(oldBalance - amount);

    Transaction t(generateTransactionId(), "WITHDRAW", accountNumber, "-", amount,
                  account->getBalance(), currentDate(), currentTime());

    try {
        fileManager.saveAccounts(accounts);
        fileManager.appendTransaction(t);
    } catch (const std::exception&) {
        account->setBalance(oldBalance);
        try { fileManager.saveAccounts(accounts); } catch (const std::exception&) { }
        throw std::runtime_error("Could not save the withdrawal to file.");
    }

    transactions.push_back(t);
    return t;
}

// ======================================================================
//  Phase 4 - money transfer
// ======================================================================

void Bank::transfer(const std::string& fromNumber, const std::string& toNumber,
                    const std::string& amountText) {
    double amount = parseAmount(amountText);
    if (amount <= 0) throw std::invalid_argument("Amount must be greater than zero.");
    if (fromNumber == toNumber)
        throw std::invalid_argument("From and To accounts must be different.");

    std::lock_guard<std::mutex> lock(mtx);
    Account* from = findByNumber(fromNumber);
    Account* to = findByNumber(toNumber);
    if (from == nullptr) throw std::out_of_range("Account " + fromNumber + " was not found.");
    if (to == nullptr) throw std::out_of_range("Account " + toNumber + " was not found.");

    if (from->getBalance() < amount) {
        throw std::invalid_argument("Insufficient balance in " + fromNumber +
                                    ". Available balance: Rs. " + formatMoney(from->getBalance()));
    }

    double fromOld = from->getBalance();
    double toOld = to->getBalance();
    from->setBalance(fromOld - amount);
    to->setBalance(toOld + amount);

    const std::string date = currentDate();
    const std::string time = currentTime();

    // Two rows are written: one for each account, so both histories are complete.
    Transaction outgoing(generateTransactionId(0), "TRANSFER_OUT", fromNumber, toNumber,
                         amount, from->getBalance(), date, time);
    Transaction incoming(generateTransactionId(1), "TRANSFER_IN", toNumber, fromNumber,
                         amount, to->getBalance(), date, time);

    try {
        fileManager.saveAccounts(accounts);
        fileManager.appendTransaction(outgoing);
        fileManager.appendTransaction(incoming);
    } catch (const std::exception&) {
        from->setBalance(fromOld);
        to->setBalance(toOld);
        try { fileManager.saveAccounts(accounts); } catch (const std::exception&) { }
        throw std::runtime_error("Could not save the transfer to file.");
    }

    transactions.push_back(outgoing);
    transactions.push_back(incoming);
}

// ======================================================================
//  Phase 5 - transaction history
// ======================================================================

std::vector<Transaction> Bank::getTransactions(const std::string& account,
                                               const std::string& type,
                                               const std::string& query) const {
    const std::string wantedAccount = toLower(trim(account));
    const std::string wantedType = toLower(trim(type));
    const std::string wanted = toLower(trim(query));

    std::lock_guard<std::mutex> lock(mtx);
    std::vector<Transaction> results;
    for (auto it = transactions.rbegin(); it != transactions.rend(); ++it) {   // newest first
        const Transaction& t = *it;

        if (!wantedAccount.empty() && toLower(t.getAccountNumber()) != wantedAccount) continue;
        if (!wantedType.empty() && toLower(t.getType()) != wantedType) continue;

        if (!wanted.empty()) {
            std::string haystack = toLower(t.getId() + " " + t.getType() + " " +
                                          t.getAccountNumber() + " " + t.getRelatedAccount() + " " +
                                          t.getDate());
            if (haystack.find(wanted) == std::string::npos) continue;
        }
        results.push_back(t);
    }
    return results;
}

// ======================================================================
//  Phase 6 - smart analytics
// ======================================================================

std::string Bank::getAnalyticsJSON() const {
    std::lock_guard<std::mutex> lock(mtx);

    double totalBalance = 0.0, totalDeposits = 0.0, totalWithdrawals = 0.0;
    double totalIn = 0.0, totalOut = 0.0, totalTransferIn = 0.0, totalTransferOut = 0.0;
    double amountSum = 0.0;
    int depositCount = 0, withdrawalCount = 0, transferCount = 0;

    std::map<std::string, int> typeCounts;
    typeCounts["DEPOSIT"] = 0;
    typeCounts["WITHDRAW"] = 0;
    typeCounts["TRANSFER_OUT"] = 0;
    typeCounts["TRANSFER_IN"] = 0;
    std::map<std::string, int> activity;   // transactions per account number

    for (const Account& a : accounts) totalBalance += a.getBalance();

    for (const Transaction& t : transactions) {
        const std::string& type = t.getType();
        typeCounts[type]++;
        activity[t.getAccountNumber()]++;
        amountSum += t.getAmount();

        if (type == "DEPOSIT") { totalDeposits += t.getAmount(); depositCount++; totalIn += t.getAmount(); }
        else if (type == "WITHDRAW") { totalWithdrawals += t.getAmount(); withdrawalCount++; totalOut += t.getAmount(); }
        else if (type == "TRANSFER_OUT") { totalTransferOut += t.getAmount(); transferCount++; totalOut += t.getAmount(); }
        else if (type == "TRANSFER_IN") { totalTransferIn += t.getAmount(); totalIn += t.getAmount(); }
    }

    // --- last six months, oldest first ---
    struct MonthRow { std::string key, label; double in = 0, out = 0; int count = 0; };
    std::vector<MonthRow> months(6);
    std::map<std::string, size_t> monthIndex;
    for (int i = 0; i < 6; i++) {
        std::tm m = monthStart(5 - i);
        std::ostringstream key, label;
        key << std::put_time(&m, "%Y-%m");
        label << std::put_time(&m, "%b %Y");
        months[i].key = key.str();
        months[i].label = label.str();
        monthIndex[months[i].key] = i;
    }
    for (const Transaction& t : transactions) {
        auto found = monthIndex.find(t.getDate().substr(0, 7));
        if (found == monthIndex.end()) continue;
        MonthRow& row = months[found->second];
        row.count++;
        if (t.getType() == "DEPOSIT" || t.getType() == "TRANSFER_IN") row.in += t.getAmount();
        else row.out += t.getAmount();
    }

    // --- highest transaction and most active account ---
    const Transaction* highest = nullptr;
    for (const Transaction& t : transactions) {
        if (highest == nullptr || t.getAmount() > highest->getAmount()) highest = &t;
    }

    const Account* mostActive = nullptr;
    int mostActiveCount = 0;
    for (const Account& a : accounts) {
        int count = activity[a.getAccountNumber()];
        if (count > mostActiveCount) { mostActive = &a; mostActiveCount = count; }
    }

    // --- top five accounts by balance ---
    std::vector<const Account*> top;
    for (const Account& a : accounts) top.push_back(&a);
    std::sort(top.begin(), top.end(), [](const Account* x, const Account* y) {
        return x->getBalance() > y->getBalance();
    });
    if (top.size() > 5) top.resize(5);

    // --- JSON ---
    std::ostringstream j;
    j << std::fixed << std::setprecision(2);
    j << "{";
    j << "\"totalAccounts\":" << accounts.size();
    j << ",\"totalTransactions\":" << transactions.size();
    j << ",\"totalBalance\":" << totalBalance;
    j << ",\"totalDeposits\":" << totalDeposits << ",\"depositCount\":" << depositCount;
    j << ",\"totalWithdrawals\":" << totalWithdrawals << ",\"withdrawalCount\":" << withdrawalCount;
    j << ",\"totalTransferIn\":" << totalTransferIn;
    j << ",\"totalTransferOut\":" << totalTransferOut;
    j << ",\"transferCount\":" << transferCount;
    j << ",\"moneyIn\":" << totalIn << ",\"moneyOut\":" << totalOut;
    j << ",\"averageTransaction\":" << (transactions.empty() ? 0.0 : amountSum / transactions.size());

    j << ",\"monthly\":[";
    for (size_t i = 0; i < months.size(); i++) {
        if (i > 0) j << ",";
        j << "{\"month\":\"" << months[i].key << "\",\"label\":\"" << months[i].label << "\","
          << "\"in\":" << months[i].in << ",\"out\":" << months[i].out
          << ",\"net\":" << months[i].in - months[i].out
          << ",\"count\":" << months[i].count << "}";
    }
    j << "]";

    j << ",\"recent\":[";
    for (size_t i = 0, shown = 0; i < transactions.size() && shown < 8; i++, shown++) {
        if (shown > 0) j << ",";
        j << transactions[transactions.size() - 1 - i].toJSON();
    }
    j << "]";

    j << ",\"typeCounts\":{";
    j << "\"DEPOSIT\":" << typeCounts["DEPOSIT"];
    j << ",\"WITHDRAW\":" << typeCounts["WITHDRAW"];
    j << ",\"TRANSFER_OUT\":" << typeCounts["TRANSFER_OUT"];
    j << ",\"TRANSFER_IN\":" << typeCounts["TRANSFER_IN"];
    j << "}";

    j << ",\"topAccounts\":[";
    for (size_t i = 0; i < top.size(); i++) {
        if (i > 0) j << ",";
        j << "{\"accountNumber\":\"" << jsonEscapeText(top[i]->getAccountNumber()) << "\","
          << "\"name\":\"" << jsonEscapeText(top[i]->getName()) << "\","
          << "\"balance\":" << top[i]->getBalance() << ","
          << "\"transactionCount\":" << activity[top[i]->getAccountNumber()] << "}";
    }
    j << "]";

    j << ",\"mostActiveAccount\":";
    if (mostActive == nullptr) {
        j << "null";
    } else {
        j << "{\"accountNumber\":\"" << jsonEscapeText(mostActive->getAccountNumber()) << "\","
          << "\"name\":\"" << jsonEscapeText(mostActive->getName()) << "\","
          << "\"count\":" << mostActiveCount << "}";
    }

    j << ",\"highestTransaction\":";
    j << (highest == nullptr ? std::string("null") : highest->toJSON());
    j << "}";
    return j.str();
}
