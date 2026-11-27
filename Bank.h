// Bank.h - The "brain" of the system. It owns all accounts and transactions
// in memory (vectors) and uses FileManager to save them.
//
// Error convention (used by every method):
//   std::invalid_argument -> the user sent bad data      (HTTP 400)
//   std::out_of_range     -> account / record not found  (HTTP 404)
//   std::runtime_error    -> something broke (e.g. file) (HTTP 500)
#ifndef BANK_H
#define BANK_H

#include <mutex>
#include <string>
#include <vector>

#include "Account.h"
#include "FileManager.h"
#include "Transaction.h"

class Bank {
private:
    std::vector<Account> accounts;
    std::vector<Transaction> transactions;
    FileManager fileManager;
    mutable std::mutex mtx;   // the server handles requests on several threads

    // --- private helpers (they do NOT lock; only public methods lock) ---
    std::string generateAccountNumber() const;
    std::string generateTransactionId(int offset = 0) const;
    Account* findByNumber(const std::string& accountNumber);
    const Account* findByNumber(const std::string& accountNumber) const;
    void checkPhoneNotUsed(const std::string& phone, const std::string& ignoreAccount) const;

public:
    Bank(const std::string& dataFolder);

    // Prepares CSV files and loads existing data into memory.
    void load();

    size_t getAccountCount() const;
    size_t getTransactionCount() const;

    // ---- Phase 2: account management ----
    Account createAccount(const std::string& name, const std::string& phone,
                          const std::string& email, const std::string& openingBalanceText);
    Account getAccount(const std::string& accountNumber) const;
    std::vector<Account> searchAccounts(const std::string& query) const;
    Account updateAccount(const std::string& accountNumber, const std::string& name,
                          const std::string& phone, const std::string& email);

    // Converts text like "1500.50" into a number. Throws invalid_argument if the
    // text is not a valid money amount.
    static double parseAmount(const std::string& text);

    // ---- Phase 3: deposit and withdrawal ----
    Transaction deposit(const std::string& accountNumber, const std::string& amountText);
    Transaction withdraw(const std::string& accountNumber, const std::string& amountText);

    // ---- Phase 4: money transfer ----
    // Moves money atomically: both balances change, or nothing changes at all.
    void transfer(const std::string& fromAccount, const std::string& toAccount,
                  const std::string& amountText);

    // ---- Phase 5: transaction history ----
    // Newest first. Empty filter text means "no filter".
    std::vector<Transaction> getTransactions(const std::string& account,
                                             const std::string& type,
                                             const std::string& query) const;

    // ---- Phase 6: smart analytics ----
    // Returns the ready-made JSON used by the dashboard and the analytics page.
    std::string getAnalyticsJSON() const;
};

#endif
