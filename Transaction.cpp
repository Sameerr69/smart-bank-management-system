// Transaction.cpp - Implementation of the Transaction class.
#include "Transaction.h"

#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>

static std::vector<std::string> splitCSV(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream ss(line);
    std::string item;
    while (std::getline(ss, item, ',')) {
        parts.push_back(item);
    }
    return parts;
}

Transaction::Transaction() : amount(0.0), balanceAfter(0.0) {}

Transaction::Transaction(const std::string& id, const std::string& type,
                         const std::string& accountNumber, const std::string& relatedAccount,
                         double amount, double balanceAfter,
                         const std::string& date, const std::string& time)
    : id(id), type(type), accountNumber(accountNumber), relatedAccount(relatedAccount),
      amount(amount), balanceAfter(balanceAfter), date(date), time(time) {}

std::string Transaction::getId() const { return id; }
std::string Transaction::getType() const { return type; }
std::string Transaction::getAccountNumber() const { return accountNumber; }
std::string Transaction::getRelatedAccount() const { return relatedAccount; }
double Transaction::getAmount() const { return amount; }
double Transaction::getBalanceAfter() const { return balanceAfter; }
std::string Transaction::getDate() const { return date; }
std::string Transaction::getTime() const { return time; }

std::string Transaction::toCSV() const {
    std::ostringstream out;
    out << id << ',' << type << ',' << accountNumber << ',' << relatedAccount << ','
        << std::fixed << std::setprecision(2) << amount << ',' << balanceAfter << ','
        << date << ',' << time;
    return out.str();
}

Transaction Transaction::fromCSV(const std::string& line) {
    std::vector<std::string> p = splitCSV(line);
    if (p.size() != 8) {
        throw std::runtime_error("Invalid transaction record: " + line);
    }
    return Transaction(p[0], p[1], p[2], p[3], std::stod(p[4]), std::stod(p[5]), p[6], p[7]);
}

std::string Transaction::toJSON() const {
    std::ostringstream out;
    out << "{\"id\":\"" << id << "\","
        << "\"type\":\"" << type << "\","
        << "\"accountNumber\":\"" << accountNumber << "\","
        << "\"relatedAccount\":\"" << relatedAccount << "\","
        << "\"amount\":" << std::fixed << std::setprecision(2) << amount << ","
        << "\"balanceAfter\":" << balanceAfter << ","
        << "\"date\":\"" << date << "\","
        << "\"time\":\"" << time << "\"}";
    return out.str();
}
