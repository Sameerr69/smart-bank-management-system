// FileManager.h - The ONLY class that reads/writes CSV files.
// Keeping file handling in one place makes the rest of the code simpler.
#ifndef FILEMANAGER_H
#define FILEMANAGER_H

#include <string>
#include <vector>

#include "Account.h"
#include "Transaction.h"

class FileManager {
private:
    std::string accountsFile;
    std::string transactionsFile;

    // Creates the file with a header row if it does not exist yet.
    void ensureFileExists(const std::string& path, const std::string& header);

public:
    FileManager(const std::string& dataFolder);

    // Called once at start-up: makes sure both CSV files exist.
    void initialize();

    // Accounts: load everything / overwrite everything
    std::vector<Account> loadAccounts();
    void saveAccounts(const std::vector<Account>& accounts);

    // Transactions: load everything / append one new row
    std::vector<Transaction> loadTransactions();
    void appendTransaction(const Transaction& t);
};

#endif
