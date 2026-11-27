// Account.h - Represents ONE bank account (a customer record + balance).
#ifndef ACCOUNT_H
#define ACCOUNT_H

#include <string>

class Account {
private:
    std::string accountNumber;   // e.g. "SB1001"
    std::string name;
    std::string phone;
    std::string email;
    double balance;
    std::string createdDate;     // YYYY-MM-DD

public:
    Account();
    Account(const std::string& accNo, const std::string& name,
            const std::string& phone, const std::string& email,
            double balance, const std::string& createdDate);

    // Getters
    std::string getAccountNumber() const;
    std::string getName() const;
    std::string getPhone() const;
    std::string getEmail() const;
    double getBalance() const;
    std::string getCreatedDate() const;

    // Setters (used for "update account information")
    void setName(const std::string& newName);
    void setPhone(const std::string& newPhone);
    void setEmail(const std::string& newEmail);
    void setBalance(double newBalance);

    // Conversion helpers for CSV storage and JSON responses
    std::string toCSV() const;
    static Account fromCSV(const std::string& line);
    std::string toJSON() const;
};

#endif
