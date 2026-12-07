// REDIS_URL, read as common/fixtures/redis/urls.json pins it for this server and the bot.
package redisbus

import (
	"errors"
	"net"
	"net/url"
	"strconv"
	"strings"
)

// DefaultPort is Redis's registered port, taken when the URL names none.
const DefaultPort = 6379

// endpoint is one Redis server as REDIS_URL names it.
type endpoint struct {
	host     string
	port     int
	tls      bool
	user     string
	password string
	db       int
}

func (e endpoint) address() string { return net.JoinHostPort(e.host, strconv.Itoa(e.port)) }

// errURL never quotes the value: a REDIS_URL may carry a password.
var errURL = errors.New("REDIS_URL must be a redis://[user:password@]host[:port][/db] URL (rediss:// for TLS)")

// parseURL reads redis://[user:password@]host[:port][/db] and its TLS twin rediss://.
func parseURL(raw string) (endpoint, error) {
	u, err := url.Parse(strings.TrimSpace(raw))
	if err != nil || u.Opaque != "" || u.RawQuery != "" || u.Fragment != "" || u.Hostname() == "" {
		return endpoint{}, errURL
	}
	ep := endpoint{host: u.Hostname(), port: DefaultPort}
	switch u.Scheme {
	case "redis":
	case "rediss":
		ep.tls = true
	default:
		return endpoint{}, errURL
	}
	if p := u.Port(); p != "" {
		if ep.port, err = strconv.Atoi(p); err != nil || ep.port < 1 || ep.port > 65535 {
			return endpoint{}, errURL
		}
	}
	if u.User != nil {
		ep.user = u.User.Username()
		ep.password, _ = u.User.Password()
	}
	if db := strings.Trim(u.Path, "/"); db != "" {
		if ep.db, err = strconv.Atoi(db); err != nil || ep.db < 0 {
			return endpoint{}, errURL
		}
	}
	return ep, nil
}
