#define _GNU_SOURCE
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>

#define DEFAULT_PIPESDIR "./pipes" // Doit correspondre à erraid
#define REQ_PIPE_NAME "erraid-request-pipe"
#define REP_PIPE_NAME "erraid-reply-pipe"
#define MAX_PATH_LEN 512
#define MAX_BUF 1024

/* Construit le chemin complet vers un pipe */
static void make_pipe_path(char *dst, size_t dstsz, const char *pipesdir, const char *name) {
    snprintf(dst, dstsz, "%s/%s", pipesdir, name);
}

/* Envoie une requête au démon et affiche la réponse */
static int send_request(const char *pipesdir, const char *request) {
    char req_path[MAX_PATH_LEN];
    char rep_path[MAX_PATH_LEN];
    make_pipe_path(req_path, sizeof(req_path), pipesdir, REQ_PIPE_NAME);
    make_pipe_path(rep_path, sizeof(rep_path), pipesdir, REP_PIPE_NAME);

    // 1. Ouverture du pipe de requête en ECRITURE
    int fd_req = open(req_path, O_WRONLY);
    if (fd_req < 0) {
        perror("Erreur ouverture pipe requête (le démon est-il lancé ?)");
        return 1;
    }

    // 2. Envoi de la commande (ex: "LIST\n")
    dprintf(fd_req, "%s\n", request);
    close(fd_req); // On ferme pour signaler la fin de l'écriture

    // 3. Ouverture du pipe de réponse en LECTURE
    int fd_rep = open(rep_path, O_RDONLY);
    if (fd_rep < 0) {
        perror("Erreur ouverture pipe réponse");
        return 1;
    }

    // 4. Lecture de la réponse
    // Protocole : Le démon envoie d'abord "OK\n" ou "ERR\n"
    FILE *fp = fdopen(fd_rep, "r");
    char line[MAX_BUF];
    
    if (fgets(line, sizeof(line), fp) == NULL) {
        fprintf(stderr, "Erreur: Pas de réponse du démon\n");
        fclose(fp);
        return 1;
    }

    // On vérifie le statut
    if (strncmp(line, "OK", 2) == 0) {
        // Tout va bien, on affiche la suite (le payload)
        while (fgets(line, sizeof(line), fp) != NULL) {
            printf("%s", line);
        }
    } else {
        // Erreur renvoyée par le démon
        fprintf(stderr, "Erreur du démon : %s", line); // line contient "ERR" ou le msg
        while (fgets(line, sizeof(line), fp) != NULL) {
            fprintf(stderr, "%s", line);
        }
    }

    fclose(fp);
    return 0;
}

void usage(const char *prog) {
    fprintf(stderr, "Usage: %s [-P pipes_dir] [-l]\n", prog);
    exit(1);
}

int main(int argc, char *argv[]) {
    int opt;
    char *pipes_dir = DEFAULT_PIPESDIR;
    int mode_list = 0;

    // Analyse des arguments ligne de commande
    while ((opt = getopt(argc, argv, "P:l")) != -1) {
        switch (opt) {
        case 'P':
            pipes_dir = optarg;
            break;
        case 'l':
            mode_list = 1;
            break;
        default:
            usage(argv[0]);
        }
    }

    // Exécution des actions
    if (mode_list) {
        send_request(pipes_dir, "LIST");
    } else {
        // Si aucune option d'action n'est donnée
        usage(argv[0]);
    }

    return 0;
}