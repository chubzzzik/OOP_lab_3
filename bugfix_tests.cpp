#include "Warehouse.h"
#include "OrderManager.h"
#include "DeliveryService.h"
#include "PaymentSystem.h"
#include "ShopMediator.h"
#include "Product.h"
#include "Attributes.h"
#include "CourierDelivery.h"
#include "PickupDelivery.h"
#include "DeliveryProxy.h"
#include "OrderStatus.h"

#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace {

std::shared_ptr<Product> makeProduct(const std::string& name, int price, double weight, int quantity){
    return std::make_shared<Product>("Test", name, Price(price), Weight(weight), Quantity(quantity));
}

void check(bool condition, const std::string& message){
    if(!condition){
        throw std::runtime_error(message);
    }
}

void testFailedCreationRollback(){
    auto warehouse = std::make_shared<Warehouse>();
    auto orders = std::make_shared<OrderManager>();
    auto deliveries = std::make_shared<DeliveryService>(1, 1, 1);
    auto payments = std::make_shared<PaymentSystem>(0);
    ShopMediator mediator(warehouse, orders, deliveries, payments);
    auto product = makeProduct("Heavy", 100, 2000.0, 1);
    warehouse->addProduct(product);
    auto delivery = std::make_shared<DeliveryProxy>(std::make_shared<CourierDelivery>(), "RU");

    bool failed = false;
    try{
        mediator.createOrder("Customer", {product}, delivery, "RU");
    }
    catch(const std::logic_error&){
        failed = true;
    }
    check(failed, "Unavailable delivery was accepted");
    check(product->getQuantity().getValue() == 1, "Stock was not restored");
    check(orders->findById(1)->getStatus() == OrderStatus::Cancelled, "Failed order is active");
}

void testQuantityAndPendingCancellation(){
    auto warehouse = std::make_shared<Warehouse>();
    auto orders = std::make_shared<OrderManager>();
    auto deliveries = std::make_shared<DeliveryService>(1, 1, 1);
    auto payments = std::make_shared<PaymentSystem>(0);
    ShopMediator mediator(warehouse, orders, deliveries, payments);
    auto product = makeProduct("Pair", 100, 1.0, 2);
    warehouse->addProduct(product);
    auto delivery = std::make_shared<DeliveryProxy>(std::make_shared<PickupDelivery>(), "RU");

    int id = mediator.createOrder("Customer", {product, product}, delivery, "RU");
    auto order = orders->findById(id);
    check(product->getQuantity().getValue() == 0, "Duplicate reservation failed");
    check(order->getTotalPrice() == 200, "Wrong price for two items");
    check(order->getTotalWeight() == 2.0, "Wrong weight for two items");
    mediator.cancelOrder(id);
    check(product->getQuantity().getValue() == 2, "Wrong quantity restored");
}

void testFailedRefundKeepsState(){
    auto warehouse = std::make_shared<Warehouse>();
    auto orders = std::make_shared<OrderManager>();
    auto deliveries = std::make_shared<DeliveryService>(1, 1, 1);
    auto payments = std::make_shared<PaymentSystem>(0);
    ShopMediator mediator(warehouse, orders, deliveries, payments);
    auto product = makeProduct("Paid", 100, 1.0, 1);
    warehouse->addProduct(product);
    int id = orders->createOrder("Customer", "RU");
    auto order = orders->findById(id);
    order->addItem(product);
    order->setDelivery(std::make_shared<PickupDelivery>());
    orders->confirmPayment(id);

    bool failed = false;
    try{
        mediator.cancelOrder(id);
    }
    catch(const std::logic_error&){
        failed = true;
    }
    check(failed, "Refund unexpectedly succeeded");
    check(order->getStatus() == OrderStatus::Paid, "Failed refund changed status");
    check(product->getQuantity().getValue() == 1, "Failed refund changed stock");
}

}

int main(){
    try{
        testFailedCreationRollback();
        testQuantityAndPendingCancellation();
        testFailedRefundKeepsState();
        std::cout << "All bugfix tests passed\n";
        return 0;
    }
    catch(const std::exception& exception){
        std::cerr << "Test failed: " << exception.what() << "\n";
        return 1;
    }
}
