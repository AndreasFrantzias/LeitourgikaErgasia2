# Εγκατάσταση

Για να μεταγλωττίσετε και να εκτελέσετε το xv6 χρειάζεστε έναν
μεταγλωττιστή για RISC-V, τον εξομοιωτή QEMU, το `zip` και την Python 3.

## Ubuntu 24.04 ή νεότερο (και WSL2 στα Windows)

Χρειάζεστε QEMU 7.2 ή νεότερο. Το Ubuntu 22.04 έχει παλαιότερη έκδοση.

```
sudo apt update
sudo apt install git build-essential gcc-riscv64-linux-gnu qemu-system-misc zip python3
```

Στα Windows, εγκαταστήστε πρώτα το WSL2 με Ubuntu και ακολουθήστε τα
ίδια βήματα μέσα στο Ubuntu.

Το macOS δεν υποστηρίζεται: χρησιμοποιήστε μια εικονική μηχανή με Ubuntu.

## Fedora

```
sudo dnf install git make gcc-riscv64-linux-gnu qemu-system-riscv-core zip python3
```

## Λήψη του κώδικα

```
git clone https://github.com/uoa-k22/xv6-project-2026.git
cd xv6-project-2026
```

Μην κάνετε fork το αποθετήριο στο GitHub. Το fork ενός δημόσιου
αποθετηρίου είναι κι αυτό δημόσιο, οπότε η λύση σας θα ήταν ορατή σε
όλους. Αν θέλετε να κρατάτε τη δουλειά σας στο GitHub, φτιάξτε ένα
**ιδιωτικό** αποθετήριο και προσθέστε το ως remote.

## Εκτέλεση

```
make qemu
```

Το xv6 ξεκινά και εμφανίζει το prompt `$`. Για να βγείτε από το QEMU,
πατήστε `Ctrl-a` και μετά `x`.
