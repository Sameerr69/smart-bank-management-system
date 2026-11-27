// Transaction.h - Represents ONE entry in the transaction history.
#ifndef TRANSACTION_H
#define TRANSACTION_H

#include <string>

class Transaction {
private:
    std::string id;              // e.g. "T00001"
    std::string type;            // DEPOSIT, WITHDRAW, TRANSFER_OUT, TRANSFER_IN
    std::string accountNumber;   // account the money moved in/out of
    std::string relatedAccount;  // other account in a transfer ("-" otherwise)
    double amount;
    double balanceAfter;         // balance of accountNumber after this transaction
    std::string date;            // YYYY-MM-DD
    std::string time;            // HH:MM:SS

public:
    Transaction();
    Transaction(const std::string& id, const std::string& type,
                const std::string& accountNumber, const std::string& relatedAccount,
                double amount, double balanceAfter,
                const std::string& date, const std::string& time);

    // Getters (transactions are never edited after being created)
    std::string getId() const;
    std::string getType() const;
    std::string getAccountNumber() const;
    std::string getRelatedAccount() const;
    double getAmount() const;
    double getBalanceAfter() const;
    std::string getDate() const;
    std::string getTime() const;

    std::string toCSV() const;
    static Transaction fromCSV(const std::string& line);
    std::string toJSON() const;
};

#endif
