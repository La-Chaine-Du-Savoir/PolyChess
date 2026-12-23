[English](./README.md) | **Français**
# PolyChess - Projet Echecs Online

Ce projet, réalisé dans un cadre universitaire, est une application de jeu d'échecs en ligne basée sur une architecture client-serveur distribuée.

## Architecture

Le système est composé de plusieurs entités qui communiquent entre elles :

1.  **Serveur Principal (`server`)**: C'est le point d'entrée de l'application. Il gère l'authentification des utilisateurs, le matchmaking, et la répartition de la charge en déléguant la création des parties à des `workers`.
2.  **Workers (`worker`)**: Ce sont des processus esclaves qui s'enregistrent auprès du serveur principal. Leur rôle est de lancer et de superviser les salles de jeu (`gameroom`) sur demande du serveur. Cette approche permet de distribuer la charge et d'isoler les parties les unes des autres.
3.  **Salles de Jeu (`gameroom`)**: Chaque salle de jeu est un processus indépendant qui gère une seule partie d'échecs. Elle communique directement avec les deux joueurs via UDP pour la transmission des coups et du tchat en temps réel.
4.  **Client (`client`)**: L'application cliente en ligne de commande que les utilisateurs lancent pour se connecter au serveur, trouver une partie, et jouer.
5.  **Seeder (`seeder`)**: Un utilitaire pour peupler la base de données avec des utilisateurs et des historiques de parties de test.

## Prérequis

- Un compilateur C (testé avec `gcc`)
- L'utilitaire `make`
- `pthread` pour la gestion des threads

## Compilation

Un `Makefile` est fourni pour automatiser la compilation.

- **Pour compiler tous les exécutables** (mode DEBUG par défaut) :
  ```bash
  make
  ```
- **Pour compiler en mode RELEASE** (avec optimisations) :
  ```bash
  make DEBUG=0
  ```
- **Pour nettoyer les fichiers de compilation** :
  ```bash
  make clean
  ```
Tous les exécutables seront générés dans le répertoire `build/`.

## Utilisation

Voici comment lancer et utiliser l'application.

### 1. Lancer le Serveur Principal

Le serveur doit être lancé en premier. Il écoute les connexions des clients et des workers.

```bash
./build/server -p <port> -n <threads>
```
- `-p <port>`: (Optionnel) Le port d'écoute du serveur. Si non spécifié, un port sera assigné automatiquement.
- `-n <threads>`: (Optionnel) Le nombre de threads à utiliser pour traiter les requêtes des clients (défaut: 5).

### 2. Lancer un ou plusieurs Workers

Les workers doivent connaître l'adresse du serveur pour s'y enregistrer.

```bash
./build/worker -si <ip_serveur> -sp <port_serveur> -p <port_worker>
```
- `-si <ip_serveur>`: (Optionnel) L'adresse IP du serveur principal (défaut: `127.0.0.1`).
- `-sp <port_serveur>`: (Optionnel) Le port du serveur principal (défaut: `8080`).
- `-p <port_worker>`: (Optionnel) Le port sur lequel le worker écoutera les ordres du serveur. Si non spécifié, un port sera assigné automatiquement.

### 3. Lancer le Client

Chaque joueur lance une instance du client pour se connecter.

```bash
./build/client <ip_serveur> <port_serveur>
```
- `<ip_serveur>`: L'adresse IP du serveur principal.
- `<port_serveur>`: Le port du serveur principal.

Une fois connecté, le client présente un menu interactif permettant de :
- S'inscrire ou se connecter.
- Rejoindre le matchmaking pour trouver un adversaire.
- Consulter son profil et l'historique de ses parties.
- Regarder des parties en tant que spectateur.

### 4. Utilitaire `seeder`

Pour remplir les fichiers `users.data` et `histories.data` avec des données de test (utilisateurs, parties pré-enregistrées), exécutez :

```bash
./build/seeder
```

## Contributeurs

- Antoine ARGAILLOT
- Thibaut SCOTO DI SUOCCIO
- Norman FRANÇOIS

