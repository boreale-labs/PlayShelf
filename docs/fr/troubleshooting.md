<!-- translated from docs/troubleshooting.md, sha256 0d5cc33f65d4 -->
# Dépannage

Que faire quand un catalogue ne peut pas être lu, qu'un serveur n'est pas trouvé, qu'un téléchargement échoue ou qu'un jeu installé ne démarre pas, et comment envoyer un rapport.

## Le catalogue ne peut pas être lu

*Le catalogue n'a pas pu être lu*, avec la raison :

- **le serveur ne répond pas** : vérifiez qu'il est allumé et que cette console est connectée au réseau.
- **Non connectée** : connectez-vous à la question que pose Pulka ou dans le profil du serveur. Voir [L'appairage](servers.md#lappairage).
- **votre session a été fermée** : le serveur n'accepte plus cette console, parce qu'elle y a été retirée ou que son accès a pris fin. Reconnectez-vous quand Pulka le propose.
- **refusé (la clé du serveur n'est pas celle épinglée)** : le serveur a été réinstallé ou a reçu un autre certificat. Choisissez *Cette console › Se déconnecter* dans le profil du serveur, puis reconnectez-vous après avoir comparé la nouvelle clé. Voir [Certificats](servers.md#certificats).
- **un autre serveur que celui qui a été appairé** : l'adresse répond maintenant avec un autre serveur ; vérifiez-la, ou appairez de nouveau.
- **le serveur ne parle pas Lantern** : l'adresse n'est pas celle d'un serveur Lantern. Un serveur d'un autre genre a besoin d'un [pont](https://github.com/boreale-labs/lantern-bridge).

**Relire**, sous le catalogue, le relit depuis le serveur.

## Aucun serveur trouvé sur le réseau

*Chercher sur ce réseau* liste les serveurs qui répondent à une demande de découverte sur le port UDP 47115 (comme les serveurs Lantern). Rien trouvé :

- le serveur est éteint, ou sur un autre réseau que la console (un Wi-Fi invité, un autre sous-réseau) ;
- un pare-feu sur l'ordinateur du serveur bloque le port UDP 47115 ;
- le serveur ne répond pas à la découverte : ajoutez-le à la main avec *Ajouter un serveur* et son adresse `https://`.

## Un téléchargement échoue

Le paquet dit pourquoi, et quoi faire : voir [Quand un téléchargement s'arrête](downloads.md#quand-un-téléchargement-sarrête).

## Un jeu installé ne démarre pas

- sys-patch ou les sigpatches manquent, ou sont plus anciens que le firmware de la console : mettez-les à jour.
- Une mise à jour ou un contenu additionnel demande un firmware plus récent que celui de la console.
- Le jeu de base manque : une mise à jour ou un contenu additionnel seul ne démarre pas. La fiche du jeu installe ce qui manque.

## Des noms ou des icônes manquent

Un jeu connu seulement par son nom de fichier prend son nom et son icône dans la base de titres : *Connexions › Informations sur les jeux › Noms et icônes › Télécharger*, puis **Mettre à jour** de temps en temps. Une source en échec le dit sous *Sources*, avec la raison. Une icône toujours absente vient de Nlib API quand la console est en ligne et que *Icônes et fiches de jeu depuis Nlib API* est activé ; un jeu qu'elle ne connaît pas n'est redemandé qu'au prochain lancement de Pulka. Une source dont la version est une date de plus de 45 jours affiche *pas mis à jour depuis N jours* sur sa ligne : elle ne publie plus, les jeux sortis depuis manquent à ses noms (la mise à jour n'y change rien ; Nlib API ou les noms du serveur prennent le relais).

## Envoyer un rapport

*Aide et à propos › Aide et diagnostic* :

- **Exporter un rapport de diagnostic** en enregistre un sur la carte SD, à joindre à un signalement de bug. Il ne contient jamais le numéro de série de la console. Ni les adresses de vos serveurs : une marque remplace chacune (`<server-1>`, `<server-2>`…), dans le journal partagé aussi.
- **Envoyer un rapport…** le met dans un gist secret de votre compte GitHub et affiche son lien avec un QR code.
- Sans réseau ni compte, le rapport peut sortir de la console en photos : en mode développeur, *Voir le rapport de diagnostic*, puis **R** l'affiche en codes QR (quatre par page, le début du journal laissé de côté s'ils étaient trop nombreux). Photographiez chaque code, dans n'importe quel ordre, et lancez `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (demande `pip install zxing-cpp pillow zstandard`) pour reconstituer le rapport ; joignez le fichier obtenu au signalement.

Un plantage est enregistré dans un fichier de plantage, que le démarrage suivant signale et propose d'envoyer.

## Le journal

*Aide et à propos › Journaux et rapports* règle ce que Pulka note pendant qu'il tourne, dans un fichier par démarrage sous `logs/sessions/` sur la carte SD :

- **Niveau enregistré** : *Erreur*, *Avertissement* et *Info* (par défaut) sont toujours proposés. *Débogage* (les étapes, avec leurs durées et leurs codes) et *Détaillé* (chaque échange et chaque valeur) apparaissent quand le mode développeur est actif ; l'éteindre ramène le niveau à *Info*. Un signalement de bug en Débogage se lit bien mieux.
- **Taille d'un fichier de journal** (de 256 Ko à 2 Mo) et **Anciens fichiers gardés** (1 à 10) : un fichier qui atteint sa taille est fermé et un nouveau commence, les plus anciens au-delà du nombre gardé sont supprimés.
- **Rapports conservés**, **Supprimer les rapports après** et **Place pour les rapports** : combien de rapports de diagnostic et de fichiers de plantage restent, par nombre, âge et taille.
- **Ouvrir le journal de l'application** montre les lignes de ce démarrage comme un terminal : l'heure, une lettre pour le niveau (en couleur), le module, le texte, le plus récent en bas. **Y** choisit le niveau affiché, **X** le module ; le panneau latéral cherche, suit les lignes récentes en direct (et met en pause), saute à l'erreur suivante, exporte ce qui est affiché (en CSV, JSON, XLSX ou PDF, dans le dossier `exports/` de Pulka sur la carte SD) ou le partage en gist GitHub ; **A** sur une ligne l'affiche en entier.

Le journal ne contient jamais de mot de passe, de jeton ni de requête d'un lien.

Retour au [README](../../README.md).
