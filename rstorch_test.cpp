#include <torch/torch.h>
#include <iostream>

int main()
{
    torch::manual_seed(42);
    torch::set_num_threads(2);
    auto x = torch::tensor({1.0f, 2.0f, 3.0f}, torch::requires_grad());
    auto y = x.square().sum();
    y.backward();
    if (!torch::allclose(x.grad(), 2 * x.detach())) {
        std::cerr << "Gradient test failed\n";
        return 1;
    }
    torch::nn::Linear model(1, 1);
    torch::optim::SGD optimizer(model->parameters(), torch::optim::SGDOptions(0.05));
    auto input = torch::tensor({{-2.0f}, {-1.0f}, {0.0f}, {1.0f}, {2.0f}});
    auto target = 3 * input + 1;
    double initial = torch::mse_loss(model->forward(input), target).item<double>();
    for (int i = 0; i < 200; ++i) {
        optimizer.zero_grad();
        auto loss = torch::mse_loss(model->forward(input), target);
        loss.backward();
        optimizer.step();
    }
    double final = torch::mse_loss(model->forward(input), target).item<double>();
    std::cout << "Gradient test passed\nInitial loss: " << initial
              << "\nFinal loss: " << final << '\n';
    if (!(final < 0.0001)) {
        std::cerr << "Training test failed\n";
        return 1;
    }
    std::cout << "LibTorch CPU smoke test passed\n";
}
