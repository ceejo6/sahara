#define _POSIX_C_SOURCE 200112L

#include <netdb.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

static int	check_uid(uid_t expected_uid)
{
	uid_t	actual;

	actual = getuid();
	printf("[PROBE] Running as UID: %d\n", (int)actual);
	if (actual != expected_uid)
	{
		fprintf(stderr, "[FAIL] Expected UID %d, got %d\n", (int)expected_uid,
			(int)actual);
		return (1);
	}
	return (0);
}

static int	check_filesystem_artifacts(void)
{
	FILE	*ca;
	FILE	*tz;

	ca = fopen("/etc/ssl/certs/ca-certificates.crt", "r");
	if (!ca)
	{
		fprintf(stderr,
				"[FAIL] Unable to open "
				"/etc/ssl/certs/ca-certificates.crt\n");
		return (2);
	}
	fclose(ca);
	tz = fopen("/usr/share/zoneinfo/UTC", "r");
	if (!tz)
	{
		fprintf(stderr, "[FAIL] Unable to open /usr/share/zoneinfo/UTC\n");
		return (2);
	}
	fclose(tz);
	printf("[PROBE] CA certificates and tzdata verified on disk.\n");
	return (0);
}

static int	connect_tcp(const char *host, const char *port)
{
	struct addrinfo	hints;
	struct addrinfo	*res;
	struct addrinfo	*rp;
	int				sockfd;
	int				gai_err;

	res = NULL;
	rp = NULL;
	sockfd = -1;
	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	gai_err = getaddrinfo(host, port, &hints, &res);
	if (gai_err != 0)
	{
		fprintf(stderr, "[FAIL] DNS getaddrinfo(%s:%s) failed: %s\n", host,
			port, gai_strerror(gai_err));
		return (-1);
	}
	for (rp = res; rp != NULL; rp = rp->ai_next)
	{
		sockfd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
		if (sockfd < 0)
		{
			continue ;
		}
		if (connect(sockfd, rp->ai_addr, rp->ai_addrlen) == 0)
		{
			break ;
		}
		close(sockfd);
		sockfd = -1;
	}
	freeaddrinfo(res);
	if (sockfd < 0)
	{
		fprintf(stderr, "[FAIL] TCP connect to %s:%s failed\n", host, port);
		return (-1);
	}
	printf("[PROBE] DNS resolution and TCP connection to %s:%s succeeded.\n",
		host, port);
	return (sockfd);
}

static int	verify_https_tls(const char *host, const char *port)
{
	int		sockfd;
	SSL_CTX	*ctx;
	SSL		*ssl;
	long	verify_result;

	sockfd = connect_tcp(host, port);
	if (sockfd < 0)
	{
		return (3);
	}
	ctx = SSL_CTX_new(TLS_client_method());
	if (!ctx)
	{
		fprintf(stderr, "[FAIL] SSL_CTX_new() failed\n");
		close(sockfd);
		return (4);
	}
	if (SSL_CTX_set_default_verify_paths(ctx) != 1)
	{
		fprintf(stderr, "[FAIL] SSL_CTX_set_default_verify_paths() failed\n");
		SSL_CTX_free(ctx);
		close(sockfd);
		return (4);
	}
	SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL);
	ssl = SSL_new(ctx);
	if (!ssl)
	{
		fprintf(stderr, "[FAIL] SSL_new() failed\n");
		SSL_CTX_free(ctx);
		close(sockfd);
		return (4);
	}
	if (SSL_set_tlsext_host_name(ssl, host) != 1 || SSL_set1_host(ssl,
			host) != 1)
	{
		fprintf(stderr,
			"[FAIL] Failed to configure SNI/hostname verification for %s\n",
			host);
		SSL_free(ssl);
		SSL_CTX_free(ctx);
		close(sockfd);
		return (4);
	}
	SSL_set_fd(ssl, sockfd);
	if (SSL_connect(ssl) != 1)
	{
		fprintf(stderr, "[FAIL] TLS handshake with %s:%s failed:\n", host,
			port);
		ERR_print_errors_fp(stderr);
		SSL_free(ssl);
		SSL_CTX_free(ctx);
		close(sockfd);
		return (5);
	}
	verify_result = SSL_get_verify_result(ssl);
	if (verify_result != X509_V_OK)
	{
		fprintf(stderr, "[FAIL] Certificate verification failed (%ld): %s\n",
			verify_result, X509_verify_cert_error_string(verify_result));
		SSL_shutdown(ssl);
		SSL_free(ssl);
		SSL_CTX_free(ctx);
		close(sockfd);
		return (6);
	}
	printf("[PROBE] TLS handshake and X.509 certificate chain verified "
			"for %s.\n",
			host);
	SSL_shutdown(ssl);
	SSL_free(ssl);
	SSL_CTX_free(ctx);
	close(sockfd);
	return (0);
}

int	main(void)
{
	if (check_uid(10001) != 0)
	{
		return (1);
	}

	if (check_filesystem_artifacts() != 0)
	{
		return (2);
	}

	const char *skip_net = getenv("SAHARA_SKIP_NET");
	if (skip_net != NULL && strcmp(skip_net, "1") == 0)
	{
		printf("[PROBE] SAHARA_SKIP_NET=1 set; skipping live DNS/HTTPS check.\n");
		printf("[PASS] Hermetic Sahara runtime invariants verified.\n");
		return (0);
	}

	int tls_rc;

	tls_rc = verify_https_tls("example.com", "443");
	if (tls_rc != 0)
	{
		return (tls_rc);
	}
	printf("[PASS] All Sahara runtime, DNS, "
			"and HTTPS TLS invariants verified.\n");
	return (0);
}