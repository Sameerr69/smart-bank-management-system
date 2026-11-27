// FileManager.cpp - CSV reading and writing.
#include "FileManager.h"

#include <fstream>
#include <iostream>
#include <stdexcept>

static const char* ACCOUNT_HEADER = "accountNumber,name,phone,email,balance,createdDate";
static const char* TRANSACTION_HEADER = "id,type,accountNumber,relatedAccount,amount,balanceAfter,date,time";

FileManager::FileManager(const std::string& dataFolder)
    : accountsFile(dataFolder + "/accounts.csv"),
      transactionsFile(dataFolder + "/transactions.csv") {}

void FileManager::ensureFileExists(const std::string& path, const std::string& header) {
    std::ifstream check(path);
    if (check.good()) return;  // file already there

    std::ofstream create(path);
    if (!create) {
        throw std::runtime_error("Cannot create file: " + path +
                                 " (does the data folder exist?)");
    }
    create << header << "\n";
}

void FileManager::initialize() {
    ensureFileExists(accountsFile, ACCOUNT_HEADER);
    ensureFileExists(transactionsFile, TRANSACTION_HEADER);
}

std::vector<Account> FileManager::loadAccounts() {
    std::vector<Account> accounts;
    std::ifstream in(accountsFile);
    if (!in) throw std::runtime_error("Cannot open " + accountsFile);

    std::string line;
    std::getline(in, line);  // skip header row
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();  // Windows line endings
        if (line.empty()) continue;
        try {
            accounts.push_back(Account::fromCSV(line));
        } catch (const std::exception& e) {
            std::cerr << "[warning] skipped bad row in accounts.csv: " << e.what() << "\n";
        }
    }
    return accounts;
}

void FileManager::saveAccounts(const std::vector<Account>& accounts) {
    std::ofstream out(accountsFile, std::ios::trunc);
    if (!out) throw std::runtime_error("Cannot write " + accountsFile);

    out << ACCOUNT_HEADER << "\n";
    for (const Account& a : accounts) {
        out << a.toCSV() << "\n";
    }
}

std::vector<Transaction> FileManager::loadTransactions() {
    std::vector<Transaction> list;
    std::ifstream in(transactionsFile);
    if (!in) throw std::runtime_error("Cannot open " + transactionsFile);

    std::string line;
    std::getline(in, line);  // skip header row
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        try {
            list.push_back(Transaction::fromCSV(line));
        } catch (const std::exception& e) {
            std::cerr << "[warning] skipped bad row in transactions.csv: " << e.what() << "\n";
        }
    }
    return list;
}

void FileManager::appendTransaction(const Transaction& t) {
    std::ofstream out(transactionsFile, std::ios::app);
    if (!out) throw std::runtime_error("Cannot write " + transactionsFile);
    out << t.toCSV() << "\n";
}
