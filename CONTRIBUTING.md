# Workflow Git — ft_irc

Ce document décrit comment on travaille à deux sur ce repo. Pas de dogme, juste les règles qu'on s'engage à suivre.

## Règle d'or

`main` doit **toujours compiler** et être dans un état stable. On ne push jamais dessus directement (c'est bloqué par la branch protection GitHub) : tout passe par une Pull Request.

## Nommage des branches

Format : `<type>/<sujet-court-en-kebab-case>`

| Type        | Usage                                              | Exemple                          |
|-------------|-----------------------------------------------------|-----------------------------------|
| `feature/`  | Nouvelle fonctionnalité                             | `feature/channel-mode`            |
| `fix/`      | Correction de bug                                   | `fix/poll-fd-leak`                |
| `refactor/` | Réorganisation sans changement de comportement      | `refactor/client-class`           |
| `docs/`     | Documentation uniquement                            | `docs/readme-resources`           |

On crée toujours la branche depuis `main` à jour (`git pull origin main` avant de partir).

## Commits

Format : `<type>: <description au présent, en anglais>`

Types : `feat`, `fix`, `refactor`, `docs`, `test`, `chore`.

```
feat: add JOIN command handling
fix: prevent double-free on client disconnect
refactor: split Server::handleClient into smaller methods
```

Un commit = un changement logique cohérent. Pas de commit "wip" ou "fix fix fix" qui traîne sur une branche qui va être mergée — on squash/reorganise avant d'ouvrir la PR si besoin.

## Pull Requests

1. Branche à jour avec `main` avant d'ouvrir la PR (rebase ou merge `main` dedans si `main` a avancé).
2. Titre clair, description courte : ce que ça fait, comment le tester si pertinent.
3. PR **petite et focalisée** : une fonctionnalité/un fix à la fois. Pas de PR de 2000 lignes qui touche 10 fichiers sans rapport.
4. **Une review obligatoire** de l'autre avant merge (configuré sur GitHub).
5. Merge en **squash** (option "Squash and merge" sur GitHub) : garde l'historique de `main` propre, une ligne par fonctionnalité.
6. Supprimer la branche après merge (bouton GitHub après le merge, ou `git branch -d`/`git push origin --delete`).

## Workflow complet (cheat-sheet)

```bash
# 1. Partir d'une main à jour
git checkout main
git pull origin main

# 2. Créer sa branche de feature
git checkout -b feature/mode-command

# 3. Travailler, committer au fil de l'avancement
git add <fichiers>
git commit -m "feat: add MODE command skeleton"
# ... autres commits ...

# 4. Si main a avancé pendant qu'on bosse (l'autre a mergé une PR)
git fetch origin
git rebase origin/main

# 5. Premier push de la branche
git push -u origin feature/mode-command
# push suivants : juste `git push`
```

Ensuite, sur GitHub (interface web, pas de commande puisque `main` est protégée) :

6. **Compare & pull request** → ouvrir la PR (titre clair + description courte).
7. L'autre review et approuve (ou demande des changements).
8. **Squash and merge** → crée un commit unique et propre sur `main`.
9. **Delete branch** (bouton qui apparaît juste après le merge).

Puis nettoyage en local :

```bash
git checkout main
git pull origin main                   # récupère le commit squashé
git branch -d feature/mode-command     # supprime la branche locale (safe, déjà mergée)
```

Et on recommence au point 1 pour la fonctionnalité suivante.

## Répartition des zones (à ajuster ensemble)

Pour éviter de se marcher dessus sur les mêmes fichiers :

- **Personne A** : _(ex: boucle réseau, `Server`, `poll()`, parsing bas niveau)_
- **Personne B** : _(ex: commandes IRC, `Channel`, `Client`, logique métier)_

Le fichier `Server.hpp`/`Client.hpp`/`Channel.hpp` (structures partagées) se discute à deux avant modif — c'est le fichier le plus susceptible de créer des conflits.

## En cas de conflit de merge

On ne résout jamais un conflit seul sur du code qu'on ne connaît pas : on s'appelle/se met autour de l'écran 5 minutes.
