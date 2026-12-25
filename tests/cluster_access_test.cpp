#include "cluster_access.hpp"
#include <cassert>
#include <iostream>
using namespace devops;
int main(){
    AccessQuery q{"demo-dev",ResourceKind::Routes,AccessVerb::List};
    auto p=review_payload(q);
    assert(p.find("\"group\":\"route.openshift.io\"")!=std::string::npos);
    assert(p.find("\"namespace\":\"demo-dev\"")!=std::string::npos);
    assert(p.find("\"resource\":\"routes\"")!=std::string::npos);
    assert(p.find("\"verb\":\"list\"")!=std::string::npos);
    q.space="";assert(review_payload(q).empty());
    q.space="foo/bar";assert(review_payload(q).empty());
    q.space="test";q.kind=ResourceKind::Deployments;assert(review_payload(q).find("\"group\":\"apps\"")!=std::string::npos);
    q.kind=ResourceKind::PVCs;assert(review_payload(q).find("persistentvolumeclaims")!=std::string::npos);
    const auto response=[](std::string status){return std::string(R"({"apiVersion":"authorization.k8s.io/v1","kind":"SelfSubjectAccessReview","status":)")+status+"}";};
    assert(parse_review(201,response(R"({"allowed":true})"))==AccessDecision::Allowed);
    assert(parse_review(200,response(R"({"allowed":false,"denied":false})"))==AccessDecision::NotAllowed);
    assert(parse_review(201,response(R"({"allowed":false,"denied":true})"))==AccessDecision::NotAllowed);
    assert(parse_review(201,response(R"({"allowed":true,"denied":true})"))==AccessDecision::Failed);
    assert(parse_review(201,response(R"({"allowed":true,"evaluationError":"error"})"))==AccessDecision::Failed);
    assert(parse_review(201,response(R"({"allowed":true,"allowed":false})"))==AccessDecision::Failed);
    assert(parse_review(201,response(R"({"allowed":false,"conditionalDecision":{}})"))==AccessDecision::Failed);
    assert(parse_review(201,response(R"({"allowed":true})")+"extra")==AccessDecision::Failed);
    assert(parse_review(401,"")==AccessDecision::Unauthenticated);
    assert(parse_review(403,"")==AccessDecision::ReviewForbidden);
    assert(parse_review(404,"")==AccessDecision::Unavailable);
    assert(parse_review(500,"")==AccessDecision::Unavailable);
    assert(parse_review(302,"")==AccessDecision::Failed);
    std::cout<<"Cluster self-review: payload and authorization response fixtures passed\n";
}
