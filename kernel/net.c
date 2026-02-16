#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "net.h"

// xv6's ethernet and IP addresses
static uint8 local_mac[ETHADDR_LEN] = { 0x52, 0x54, 0x00, 0x12, 0x34, 0x56 };
static uint32 local_ip = MAKE_IP_ADDR(10, 0, 2, 15);

// qemu host's ethernet address.
static uint8 host_mac[ETHADDR_LEN] = { 0x52, 0x55, 0x0a, 0x00, 0x02, 0x02 };

static struct spinlock netlock;

#define PORT_COUNT 65536
#define QMAX 16
#define MAX_BOUND_PORTS 256
struct packet {
  uint64 bufaddr;
  uint32 len;
  uint32 ip_addr;
  uint16 sport;
};

struct port {
  struct proc *boundproc; // what process is bound to this port?
  struct packet queue[QMAX]; // waiting payloads to be received
  uint8 head;
  uint8 tail;
  uint8 count;
  uint8 index; // temporary compatibility while recv/ip_rx are being fixed
};


// Sparse global map from UDP port number to bound-port state.
static struct port *ports[PORT_COUNT];
static struct port port_pool[MAX_BOUND_PORTS];
static uint8 port_pool_used[MAX_BOUND_PORTS];

void
netinit(void)
{
  initlock(&netlock, "netlock");
}


//
// bind(int port)
// prepare to receive UDP packets address to the port,
// i.e. allocate any queues &c needed.
//
uint64
sys_bind(void)
{
  int portnum;
  argint(0, &portnum);
  if(portnum < 0 || portnum >= PORT_COUNT)
    return -1;

  acquire(&netlock);
  struct port *p = ports[portnum];
  if(p != 0){
    if(p->boundproc == myproc()){
      release(&netlock);
      return 0;
    }
    release(&netlock);
    return -1;
  }

  p = 0;
  for(int i = 0; i < MAX_BOUND_PORTS; i++){
    if(port_pool_used[i] == 0){
      port_pool_used[i] = 1;
      p = &port_pool[i];
      break;
    }
  }
  if(p == 0){
    release(&netlock);
    return -1;
  }
  memset(p, 0, sizeof(*p));
  p->boundproc = myproc();
  ports[portnum] = p;

  release(&netlock);
  return 0;
}

//
// unbind(int port)
// release any resources previously created by bind(port);
// from now on UDP packets addressed to port should be dropped.
//
uint64
sys_unbind(void)
{
  //
  // Optional: Your code here.
  //

  return 0;
}

//
// recv(int dport, int *src, short *sport, char *buf, int maxlen)
// if there's a received UDP packet already queued that was
// addressed to dport, then return it.
// otherwise wait for such a packet.
//
// sets *src to the IP source address.
// sets *sport to the UDP source port.
// copies up to maxlen bytes of UDP payload to buf.
// returns the number of bytes copied,
// and -1 if there was an error.
//
// dport, *src, and *sport are host byte order.
// bind(dport) must previously have been called.
//
uint64
sys_recv(void)
{
  int dport;
  uint64 srcaddr;
  uint64 sportaddr;
  uint64 bufaddr;
  int maxlen;

  argint(0, &dport);
  argaddr(1, &srcaddr);
  argaddr(2, &sportaddr);
  argaddr(3, &bufaddr);
  argint(4, &maxlen);
  if(dport < 0 || dport >= PORT_COUNT || maxlen < 0)
    return -1;

  acquire(&netlock);
  struct port *p = ports[dport];
  if(p == 0 || p->boundproc == 0){
    release(&netlock);
    return -1;
  }

  while(p->count == 0){
    if(killed(myproc())){
      release(&netlock);
      return -1;
    }
    sleep(p, &netlock);
  }

  int qidx = p->head;
  struct packet pkt = p->queue[qidx];
  memset(&p->queue[qidx], 0, sizeof(struct packet));
  p->head = (p->head + 1) % QMAX;
  p->count--;
  release(&netlock);

  char *frame = (char *)pkt.bufaddr;
  int framelen = pkt.len;
  if(frame == 0 || framelen < sizeof(struct eth) + sizeof(struct ip) + sizeof(struct udp)){
    if(frame)
      kfree(frame);
    return -1;
  }

  struct eth *eth = (struct eth *)frame;
  struct ip *ip = (struct ip *)(eth + 1);
  int iphlen = (ip->ip_vhl & 0x0f) * 4;
  if(iphlen < sizeof(struct ip) ||
     framelen < sizeof(struct eth) + iphlen + sizeof(struct udp)){
    kfree(frame);
    return -1;
  }

  struct udp *udp = (struct udp *)((char *)ip + iphlen);
  int payload_len = ntohs(udp->ulen) - sizeof(struct udp);
  int max_payload = framelen - (sizeof(struct eth) + iphlen + sizeof(struct udp));
  if(payload_len < 0){
    kfree(frame);
    return -1;
  }
  if(payload_len > max_payload)
    payload_len = max_payload;

  int copylen = payload_len;
  if(copylen > maxlen)
    copylen = maxlen;

  char *payload = (char *)(udp + 1);
  uint32 src = pkt.ip_addr;
  uint16 sport = pkt.sport;
  struct proc *pr = myproc();

  if(copyout(pr->pagetable, srcaddr, (char *)&src, sizeof(src)) < 0 ||
     copyout(pr->pagetable, sportaddr, (char *)&sport, sizeof(sport)) < 0 ||
     copyout(pr->pagetable, bufaddr, payload, copylen) < 0){
    kfree(frame);
    return -1;
  }

  kfree(frame);
  return copylen;
}

// This code is lifted from FreeBSD's ping.c, and is copyright by the Regents
// of the University of California.
static unsigned short
in_cksum(const unsigned char *addr, int len)
{
  int nleft = len;
  const unsigned short *w = (const unsigned short *)addr;
  unsigned int sum = 0;
  unsigned short answer = 0;

  /*
   * Our algorithm is simple, using a 32 bit accumulator (sum), we add
   * sequential 16 bit words to it, and at the end, fold back all the
   * carry bits from the top 16 bits into the lower 16 bits.
   */
  while (nleft > 1)  {
    sum += *w++;
    nleft -= 2;
  }

  /* mop up an odd byte, if necessary */
  if (nleft == 1) {
    *(unsigned char *)(&answer) = *(const unsigned char *)w;
    sum += answer;
  }

  /* add back carry outs from top 16 bits to low 16 bits */
  sum = (sum & 0xffff) + (sum >> 16);
  sum += (sum >> 16);
  /* guaranteed now that the lower 16 bits of sum are correct */

  answer = ~sum; /* truncate to 16 bits */
  return answer;
}

//
// send(int sport, int dst, int dport, char *buf, int len)
//
uint64
sys_send(void)
{
  struct proc *p = myproc();
  int sport;
  int dst;
  int dport;
  uint64 bufaddr;
  int len;

  argint(0, &sport);
  argint(1, &dst);
  argint(2, &dport);
  argaddr(3, &bufaddr);
  argint(4, &len);

  int total = len + sizeof(struct eth) + sizeof(struct ip) + sizeof(struct udp);
  if(total > PGSIZE)
    return -1;

  char *buf = kalloc(); // page for the ethernet header
  if(buf == 0){
    printf("sys_send: kalloc failed\n");
    return -1;
  }
  memset(buf, 0, PGSIZE);

  struct eth *eth = (struct eth *) buf;
  // record our host mac and local mac addresses
  // in the ethernet header
  memmove(eth->dhost, host_mac, ETHADDR_LEN);
  memmove(eth->shost, local_mac, ETHADDR_LEN);
  eth->type = htons(ETHTYPE_IP);

  // put the ip header right after the ethernet header
  struct ip *ip = (struct ip *)(eth + 1);
  ip->ip_vhl = 0x45; // version 4, header length 4*5
  ip->ip_tos = 0;
  ip->ip_len = htons(sizeof(struct ip) + sizeof(struct udp) + len);
  ip->ip_id = 0;
  ip->ip_off = 0;
  ip->ip_ttl = 100;
  ip->ip_p = IPPROTO_UDP;
  ip->ip_src = htonl(local_ip);
  ip->ip_dst = htonl(dst);
  ip->ip_sum = in_cksum((unsigned char *)ip, sizeof(*ip));

  // udp header right after the ip header
  struct udp *udp = (struct udp *)(ip + 1);
  udp->sport = htons(sport);
  udp->dport = htons(dport);
  udp->ulen = htons(len + sizeof(struct udp));

  // payload right after the udp header
  char *payload = (char *)(udp + 1);
  // user is calling send(), payload user wants to send is in user
  // space, so copy in from user space
  if(copyin(p->pagetable, payload, bufaddr, len) < 0){
    kfree(buf);
    printf("send: copyin failed\n");
    return -1;
  }

  // give to the e1000 driver to place on the transmit ring buffer
  // so that the e1000 device can read and transmit it for us
  // will hold a reference to buf and free it if tramsmission failed
  if(e1000_transmit(buf, total) < 0){
    kfree(buf);
    return -1;
  }

  return 0;
}

void
ip_rx(char *buf, int len)
{
  // don't delete this printf; make grade depends on it.
  static int seen_ip = 0;
  if(seen_ip == 0)
    printf("ip_rx: received an IP packet\n");
  seen_ip = 1;

  if(len < sizeof(struct eth) + sizeof(struct ip) + sizeof(struct udp)){
    kfree(buf);
    return;
  }

  struct eth *eth = (struct eth *)buf;
  struct ip *ip = (struct ip *)(eth + 1);
  int iphlen = (ip->ip_vhl & 0x0f) * 4;
  if(iphlen < sizeof(struct ip) ||
     len < sizeof(struct eth) + iphlen + sizeof(struct udp) ||
     ip->ip_p != IPPROTO_UDP){
    kfree(buf);
    return;
  }

  struct udp *udp = (struct udp *)((char *)ip + iphlen);
  uint16 dport = ntohs(udp->dport);
  uint16 sport = ntohs(udp->sport);
  uint32 ip_addr = ntohl(ip->ip_src);

  acquire(&netlock);
  struct port *p = ports[dport];
  if(p == 0 || p->boundproc == 0 || p->count >= QMAX){
    release(&netlock);
    kfree(buf);
    return;
  }

  struct packet *pkt = &p->queue[p->tail];
  pkt->bufaddr = (uint64)buf;
  pkt->len = len;
  pkt->sport = sport;
  pkt->ip_addr = ip_addr;
  p->tail = (p->tail + 1) % QMAX;
  p->count++;
  release(&netlock);

  // I just received a packet. I should probably wake the process sleeping
  // on this port
  wakeup(p);
}

//
// send an ARP reply packet to tell qemu to map
// xv6's ip address to its ethernet address.
// this is the bare minimum needed to persuade
// qemu to send IP packets to xv6; the real ARP
// protocol is more complex.
//
void
arp_rx(char *inbuf)
{
  static int seen_arp = 0;

  if(seen_arp){
    kfree(inbuf);
    return;
  }
  printf("arp_rx: received an ARP packet\n");
  seen_arp = 1;

  struct eth *ineth = (struct eth *) inbuf;
  struct arp *inarp = (struct arp *) (ineth + 1);

  char *buf = kalloc();
  if(buf == 0)
    panic("send_arp_reply");
  
  struct eth *eth = (struct eth *) buf;
  memmove(eth->dhost, ineth->shost, ETHADDR_LEN); // ethernet destination = query source
  memmove(eth->shost, local_mac, ETHADDR_LEN); // ethernet source = xv6's ethernet address
  eth->type = htons(ETHTYPE_ARP);

  struct arp *arp = (struct arp *)(eth + 1);
  arp->hrd = htons(ARP_HRD_ETHER);
  arp->pro = htons(ETHTYPE_IP);
  arp->hln = ETHADDR_LEN;
  arp->pln = sizeof(uint32);
  arp->op = htons(ARP_OP_REPLY);

  memmove(arp->sha, local_mac, ETHADDR_LEN);
  arp->sip = htonl(local_ip);
  memmove(arp->tha, ineth->shost, ETHADDR_LEN);
  arp->tip = inarp->sip;

  if(e1000_transmit(buf, sizeof(*eth) + sizeof(*arp)) < 0)
    kfree(buf);

  kfree(inbuf);
}

void
net_rx(char *buf, int len)
{
  struct eth *eth = (struct eth *) buf;

  if(len >= sizeof(struct eth) + sizeof(struct arp) &&
     ntohs(eth->type) == ETHTYPE_ARP){
    arp_rx(buf);
  } else if(len >= sizeof(struct eth) + sizeof(struct ip) &&
     ntohs(eth->type) == ETHTYPE_IP){
    ip_rx(buf, len);
  } else {
    kfree(buf);
  }
}
