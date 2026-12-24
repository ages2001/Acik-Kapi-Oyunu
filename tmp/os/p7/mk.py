import sys, hashlib
from asn1crypto import cms, core, algos, x509
d = open('/tmp/os/sig.der','rb').read(); out='/tmp/os/p7/'
def load(): return cms.ContentInfo.load(d)
def save(n, ci): open(out+n,'wb').write(ci.dump(force=True)); print(n, len(ci.dump(force=True)))
ci = load(); si = ci['content']['signer_infos'][0]
print('digest', si['digest_algorithm']['algorithm'].native, 'sig', si['signature_algorithm']['algorithm'].native, 'content', ci['content']['encap_content_info']['content_type'].native, 'certs', len(ci['content']['certificates']))
print('unsigned', [a['type'].native for a in si['unsigned_attrs']]); print('signed', [a['type'].native for a in si['signed_attrs']])
print('digest params', [a.native for a in ci['content']['digest_algorithms']], si['digest_algorithm'].dump().hex(), si['signature_algorithm'].dump().hex())
open(out+'A.P7','wb').write(d)
def sd(ci): return ci['content']
def nounsigned(ci):
    s=ci['content']['signer_infos'][0]; ci['content']['signer_infos']=cms.SignerInfos([cms.SignerInfo({k:s[k] for k in ('version','sid','digest_algorithm','signed_attrs','signature_algorithm','signature')})])
def variants():
    c=load(); nounsigned(c); save('B.P7',c)
    c=load(); cs=c['content']['certificates']; keep=[x for x in cs if x.chosen.subject.native.get('common_name')=='Akeo Consulting']; c['content']['certificates']=cms.CertificateSet(keep); save('C.P7',c)
    c=load(); c['content']['certificates']=cms.CertificateSet([]); save('D.P7',c)
    c=load(); s=c['content']['signer_infos'][0]; s['digest_algorithm']=algos.DigestAlgorithm({'algorithm':'sha1','parameters':core.Null()}); c['content']['digest_algorithms']=cms.DigestAlgorithms([s['digest_algorithm']]); save('E.P7',c)
    c=load(); nounsigned(c); c['content']['certificates']=cms.CertificateSet([]); save('F.P7',c)
    c=load(); nounsigned(c); s=c['content']['signer_infos'][0]; s['digest_algorithm']=algos.DigestAlgorithm({'algorithm':'sha1','parameters':core.Null()}); c['content']['digest_algorithms']=cms.DigestAlgorithms([s['digest_algorithm']]); save('G.P7',c)
variants()
