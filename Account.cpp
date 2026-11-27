// Account.cpp - Implementation of the Account class.
#include "Account.h"

#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>

// Splits "a,b,c" into {"a","b","c"}. Local helper, only used in this file.
static std::vector<std::string> splitCSV(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream ss(line);
    std::string item;
    while (std::getline(ss, item, ',')) {
        parts.push_back(item);
    }
    return parts;
}

// Escapes " and \ so the text is safe inside a JSON string.
static std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

Account::Account() : balance(0.0) {}

Account::Account(const std::string& accNo, const std::string& name,
                 const std::string& phone, const std::string& email,
                 double balance, const std::string& createdDate)
    : accountNumber(accNo), name(name), phone(phone), email(email),
      balance(balance), createdDate(createdDate) {}

std::string Account::getAccountNumber() const { return accountNumber; }
std::string Account::getName() const { return name; }
std::string Account::getPhone() const { return phone; }
std::string Account::getEmail() const { return email; }
double Account::getBalance() const { return balance; }
std::string Account::getCreatedDate() const { return createdDate; }

void Account::setName(const std::string& newName) { name = newName; }
void Account::setPhone(const std::string& newPhone) { phone = newPhone; }
void Account::setEmail(const std::string& newEmail) { email = newEmail; }
void Account::setBalance(double newBalance) { balance = newBalance; }

std::string Account::toCSV() const {
    std::ostringstream out;
    out << accountNumber << ',' << name << ',' << phone << ',' << email << ','
        << std::fixed << std::setprecision(2) << balance << ',' << createdDate;
    return out.str();
}

Account Account::fromCSV(const std::string& line) {
    std::vector<std::string> p = splitCSV(line);
    if (p.size() != 6) {
        throw std::runtime_error("Invalid account record: " + line);
    }
    return Account(p[0], p[1], p[2], p[3], std::stod(p[4]), p[5]);
}

std::string Account::toJSON() const {
    std::ostringstream out;
    out << "{\"accountNumber\":\"" << jsonEscape(accountNumber) << "\","
        << "\"name\":\"" << jsonEscape(name) << "\","
        << "\"phone\":\"" << jsonEscape(phone) << "\","
        << "\"email\":\"" << jsonEscape(email) << "\","
        << "\"balance\":" << std::fixed << std::setprecision(2) << balance << ","
        << "\"createdDate\":\"" << createdDate << "\"}";
    return out.str();
}
